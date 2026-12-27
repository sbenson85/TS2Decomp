// Differential tests for cTSAudioAmbienceSystem's loaders (src/audio/cTSAudioAmbienceSystemScene.size.cpp).
//
// Each round builds a system on each side (the original's constructor 0x2229db and ours), gives it a scene and property
// sets, and calls one loader directly: LoadNodeConstants 0x22515a, LoadPrimitiveClassIds 0x2250a2, LoadLayers 0x224ce3 (over
// real layers of the side, whose Init is in tests/ts_audio_ambience_layer.cpp), SetupLotPartitions 0x223cb4,
// SetupNeighborhoodPartitions 0x22418d, AddObjectNodes 0x2232e1 (AddObjectNode 0x22318c, GetObjectNodeNames 0x224646,
// ParseNodeNames 0x2239d3), AddTileNodes 0x222d78 and AddNeighborhoodNodes 0x22334d. Compared: the answer, the log lines
// by their text, the partitions set up and the nodes added (by content, in order), the fields the loaders write, the
// room counts, every reference count, and the blocks left on the heap.
//
// The world, the neighbourhood, the objects and the lots are fakes whose getters answer from the test's data and are not
// logged: the original asks for some of them (the globals' neighbourhood, a lot's size, an object's string owner) several
// times over, which has no side effect. The world module's helpers are stood in for on both sides by functions of their
// arguments: TileCentreOnGround 0x7dd660, WithGroundHeight 0x7dddc0, FixedToPosition 0x7dcc00, IsPointInLotRoadZone
// 0x7e1420, AnyCornerAboveGround 0x7e2400; and the string tables' text, cTSString::Construct 0x1d0df0.
//
// 0x2250a2: with a resource manager only: the original calls a missing one through null (0x2250da), and ours alike.
// testselect: src/audio/cTSAudioAmbienceProperties.size.cpp
#include "difftest.h"
#include "ts_audio_ambience_fixture.h"

#include "audio/cTSAudioAmbienceSceneCache.h"
#include "audio/cTSAudioAmbienceSceneNode.h"
#include "audio/cTSAudioAmbienceSystem.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <list>
#include <new>
#include <random>

namespace {

using namespace ambfx;
using nGZCompGeom::Vec3;
using svcfx::F;
using svcfx::Obj;
using System = cTSAudioAmbienceSystem;

constexpr uint32_t kFrameworkCell = 0x10c9378, kFrameworkCache = 0x10f5194, kWorldCell = 0x10cc45c;

enum : unsigned {
    kService, kResources, kRenderer, kGlobals, kNeighborhood, kTerrain, kOccupants, kWorld, kWorldTerrain, kPartitionManager,
    kObjectTable, kPlant0, kPlant1, kPlant2, kLot0, kLot1, kLot2,
};
constexpr unsigned kPlants = 3, kLots = 3, kObjects = 6;

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }
template <class R> void Getter(Obj &object, unsigned slot, R fn) { object.table[slot] = reinterpret_cast<void *>(fn); }

// A number from an argument list, the same on both sides.
uint32_t Mix(std::initializer_list<uint32_t> words)
{
    uint32_t h = 0x811c9dc5;
    for (uint32_t w : words) h = (h ^ w) * 0x01000193, h ^= h >> 15;
    return h;
}

// ---- the scene ----
class FakeScene : public cITSAudioAmbienceSceneCache {
public:
    int32_t mRefs = 1000;
    std::list<cITSAudioAmbienceScenePartition *> mActive;
    std::vector<cITSAudioAmbienceSceneNode *> mNodes;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return uint32_t(++mRefs); }
    uint32_t Release() override { return uint32_t(--mRefs); }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    void SetupPartitions(const nGZCompGeom::BoundBox *bounds, float size) override
    {
        Ev(0x5e70), LogPoint(bounds->min), LogPoint(bounds->max), Ev(Bits(size));
    }
    void Clear() override {}
    void AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate) override
    {
        Ev(0xadd), Ev(node->GetTypeId()), Ev(node->GetFlags()), Ev(node->GetUnidentified10());
        LogPoint(*node->GetPosition()), Ev(mergeIfDuplicate);
        node->AddRef();
        mNodes.push_back(node);
    }
    void RemoveNode(cITSAudioAmbienceSceneNode *) override {}
    std::list<cITSAudioAmbienceScenePartition *> *GetActivePartitions() override { return &mActive; }
    std::list<cITSAudioAmbienceScenePartition *> *QueryActivePartitions(const nGZCompGeom::Vec3 *, float, float) override { return &mActive; }

    // The nodes let go: how many references each had left (1: the scene's).
    void ReleaseNodes(Blob &b)
    {
        for (cITSAudioAmbienceSceneNode *node : mNodes) b.push_back(node->Release());
        mNodes.clear();
    }
};

// ---- the world's data ----
struct FakeObject {
    void **table;
    unsigned index;
    bool inWorld, hasInfo;
    unsigned own, semiGlobal; // 1 + the string owner's group; 0: none
    int32_t fixed[2];
    int16_t level;
    void *slots[72];
};
struct World {
    bool hasResources, hasSet, hasGlobals, hasNeighborhood, hasOccupants, found, hasWorld;
    int32_t minX, minY, minLevel, maxX, maxY, maxLevel;
    uint32_t salt;
    int32_t width, height;
    float lowest, highest, water, cellSize;
    FakeProperties tuning, constants, layerDefaults, layer;
    FakeObject objects[kObjects];
    std::list<void *> objectList;
    std::string texts[4];
    Vec3 plants[kPlants];
    uint8_t plantTypes[kPlants];
    int32_t lotBounds[kLots][4];
    bool lotFlags[kLots];
    unsigned lots, nextLot;
    int32_t infoRefs;
};
std::unique_ptr<World> gWorld;

uint32_t GetSystemService(Obj *, uint32_t *a)
{
    if (a[0] != 0x056b906e || a[1] != 0x656b8efc || !gWorld->hasResources) return 0x100;
    ++F(kResources).refs;
    *At<void *>(a[2]) = &F(kResources);
    return 1;
}
// The set of a key: the system's own three by the hashed names' cells, the layers' default, and layers for even names.
uint32_t GetResource(Obj *, uint32_t *a)
{
    const auto &key = *At<cGZPersistResourceKey>(a[0]);
    for (uint32_t word : {key.type, key.group, key.instance, key.resource}) Ev(word);
    FakeProperties *set = nullptr;
    if (key.instance == 0x540 || key.instance == 0x548) set = gWorld->hasSet ? &gWorld->constants : nullptr;
    else if (key.instance == 0x550) set = gWorld->hasSet ? &gWorld->tuning : nullptr;
    else if (key.instance == 0xdef) set = &gWorld->layerDefaults;
    else set = key.instance & 1 ? nullptr : &gWorld->layer;
    if (!set) return 0x7700;
    set->AddRef();
    *At<cIGZPropertySetString *>(a[2]) = set;
    return 0x7701;
}

void *__fastcall NeighborhoodOf(Obj *, void *) { return gWorld->hasNeighborhood ? &F(kNeighborhood) : nullptr; }
void *__fastcall TerrainOf(Obj *, void *) { return &F(kTerrain); }
void *__fastcall OccupantsOf(Obj *, void *) { return gWorld->hasOccupants ? &F(kOccupants) : nullptr; }
void *__fastcall ObjectTableOf(Obj *, void *) { return &F(kObjectTable); }
void *__fastcall ObjectsOf(Obj *, void *) { return &gWorld->objectList; }

float __fastcall CellSize(Obj *, void *) { return gWorld->cellSize; }
uint32_t __fastcall Width(Obj *, void *) { return uint32_t(gWorld->width); }
uint32_t __fastcall Height(Obj *, void *) { return uint32_t(gWorld->height); }
uint32_t FirstLot(Obj *, uint32_t *) { return gWorld->nextLot = 1, gWorld->lots ? P(&F(kLot0)) : 0; }
uint32_t NextLot(Obj *, uint32_t *) { return gWorld->nextLot < gWorld->lots ? P(&F(kLot0 + gWorld->nextLot++)) : 0; }
bool __fastcall LotFlag(Obj *self, void *) { return gWorld->lotFlags[self->id - 200 - kLot0]; }
void __fastcall LotBounds(Obj *self, void *, int32_t *rect) { std::copy_n(gWorld->lotBounds[self->id - 200 - kLot0], 4, rect); }

void __fastcall HeightRange(Obj *, void *, const int32_t *rect, float *low, float *high)
{
    for (int i = 0; i < 4; ++i) Ev(uint32_t(rect[i]));
    *low = gWorld->lowest, *high = gWorld->highest;
}
float __fastcall WaterLevel(Obj *, void *) { return gWorld->water; }
float __fastcall CellHeight(Obj *, void *, int32_t x, int32_t y) { return float(Mix({gWorld->salt, uint32_t(x), uint32_t(y)}) % 16) * 1.3f; }
float __fastcall CellWater(Obj *, void *, int32_t x, int32_t y) { return float(int(Mix({gWorld->salt, 7, uint32_t(x), uint32_t(y)}) % 5) - 2); }

uint32_t FindOccupants(Obj *, uint32_t *a)
{
    for (int i = 0; i < 4; ++i) Ev(At<uint32_t>(a[0])[i]);
    Ev(a[1] & 0xff);
    if (!gWorld->found) return 0x100;
    for (unsigned i = 0; i < kPlants; ++i) At<ServiceRefVector>(a[2])->PushBack(&F(kPlant0 + i));
    return 0x101;
}
uint8_t __fastcall PlantType(Obj *self, void *) { return gWorld->plantTypes[self->id - 200 - kPlant0]; }
void __fastcall PlantPosition(Obj *self, void *, Vec3 *out) { *out = gWorld->plants[self->id - 200 - kPlant0]; }

float __fastcall TileSize(Obj *, void *) { return 1.5f; }
float __fastcall WallHeight(Obj *, void *) { return 3.0f; }
float __fastcall Ground(Obj *, void *, int32_t x, int32_t y) { return float(int(Mix({gWorld->salt, 1, uint32_t(x), uint32_t(y)}) % 64) - 32) * 0.37f; }
int32_t __fastcall MinX(Obj *, void *) { return gWorld->minX; }
int32_t __fastcall MinY(Obj *, void *) { return gWorld->minY; }
int32_t __fastcall MinLevel(Obj *, void *) { return gWorld->minLevel; }
int32_t __fastcall MaxX(Obj *, void *) { return gWorld->maxX; }
int32_t __fastcall MaxY(Obj *, void *) { return gWorld->maxY; }
int32_t __fastcall MaxLevel(Obj *, void *) { return gWorld->maxLevel; }
void *__fastcall WorldTerrain(Obj *, void *) { return &F(kWorldTerrain); }
void *__fastcall WorldPartitions(Obj *, void *) { return &F(kPartitionManager); }
bool __fastcall InWorld(Obj *, void *, const uint32_t *point) { return point[0] == 1 && point[1] == 2 && point[2] == 3; }
float __fastcall SurfaceHeight(Obj *, void *, float x, float y) { return float(Mix({gWorld->salt, 2, Bits(x), Bits(y)}) % 100) * 0.1f; }
uint32_t __fastcall RoomAt(Obj *, void *, const float *point, int32_t kind, uint32_t exact)
{
    static const int16_t kRooms[] = {0, 1, 2, 2, 0, -1, 17, 1};
    const uint32_t at = Mix({gWorld->salt, 3, Bits(point[0]), Bits(point[1]), Bits(point[2]), uint32_t(kind), exact & 0xff});
    return 0x5a5a0000 | uint16_t(kRooms[at % 8]); // the answer is the low half
}

float *__cdecl StandTileOnGround(float *out, const int32_t *tile)
{
    out[0] = float(tile[0]) + 0.5f, out[1] = float(tile[1]) + 0.5f;
    out[2] = float(Mix({gWorld->salt, 4, uint32_t(tile[0]), uint32_t(tile[1]), uint32_t(tile[2])}) % 40) * 0.3f;
    return out;
}
float *__cdecl StandGroundHeight(float *out, const float *in)
{
    const float height = float(int(Mix({gWorld->salt, 5, Bits(in[0]), Bits(in[1]), Bits(in[2])}) % 64) - 20) * 0.21f;
    out[0] = in[0], out[1] = in[1], out[2] = height;
    return out;
}
float *__cdecl StandFixed(float *out, const int32_t *fixed, int32_t level)
{
    out[0] = float(fixed[0]), out[1] = float(fixed[1]), out[2] = float(level);
    return out;
}
bool __cdecl StandRoadZone(const float *point, uint32_t flags) { return Mix({gWorld->salt, 6, Bits(point[0]), Bits(point[1]), Bits(point[2]), flags}) % 4 == 0; }
bool __cdecl StandAboveGround(const uint32_t *tile) { return Mix({gWorld->salt, 8, tile[0], tile[1], tile[2]}) % 3 == 0; }

// ---- objects ----
uint32_t __fastcall OwnerGroup(void *owner, void *) { return static_cast<uint32_t *>(owner)[1]; }
void *gOwnerTable[12];
uint32_t gOwners[4][2]; // {table, group}

struct FakeInfo {
    void **table;
    FakeObject *object;
};
FakeInfo gInfos[kObjects];
void *gInfoTable[71];
void *Owner(unsigned index) { return index ? &gOwners[index - 1] : nullptr; }
uint32_t __fastcall InfoAddRef(FakeInfo *, void *) { return uint32_t(++gWorld->infoRefs); }
uint32_t __fastcall InfoRelease(FakeInfo *, void *) { return uint32_t(--gWorld->infoRefs); }
void *__fastcall InfoOwn(FakeInfo *self, void *) { return Owner(self->object->own); }
void *__fastcall InfoSemiGlobal(FakeInfo *self, void *) { return Owner(self->object->semiGlobal); }

void *__fastcall ObjectInfo(FakeObject *self, void *) { return self->hasInfo ? &gInfos[self->index] : nullptr; }
void *__fastcall ObjectFixed(FakeObject *self, void *) { return self->fixed; }
uint32_t __fastcall ObjectLevel(FakeObject *self, void *) { return 0x5a5a0000 | uint16_t(self->level); }
void *__fastcall ObjectPlace(FakeObject *self, void *, uint32_t *out)
{
    out[0] = 1, out[1] = 2, out[2] = self->inWorld ? 3 : 4;
    return out;
}

cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags, uint32_t type)
{
    Ev(0x1d0df0), Ev(table & 0xffff), Ev(entry & 0xffff), Ev(group), Ev(flags & 0xff), Ev(type);
    new (&self->mString) cRZString(gWorld->texts[group & 3].c_str());
    return self;
}

std::string RandomNames(std::mt19937 &rng)
{
    static const char *const kNames[] = {"tree", "bush", "water", "tree:big", "bush:big", "water:odd", "odd", "tree:", ":big", " tree ", "a:b:c", "tree:bad", "bad:big"};
    std::string list;
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i) list += std::string(i ? "," : "") + kNames[rng() % 13];
    return list;
}

void BuildWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 104729 + 3);
    svcfx::ResetAll();
    gWorld = std::make_unique<World>();
    World &w = *gWorld;
    w.hasResources = rng() % 8 != 0;
    w.hasSet = rng() % 8 != 0;
    w.hasGlobals = rng() % 8 != 0;
    w.hasNeighborhood = rng() % 8 != 0;
    w.hasOccupants = rng() % 8 != 0;
    w.found = rng() % 8 != 0;
    w.hasWorld = rng() % 8 != 0;
    w.minX = int32_t(rng() % 3) - 1, w.minY = int32_t(rng() % 3), w.minLevel = int32_t(rng() % 2) - 1;
    w.maxX = w.minX + int32_t(rng() % 5), w.maxY = w.minY + int32_t(rng() % 4), w.maxLevel = w.minLevel + int32_t(rng() % 3);
    w.salt = rng();
    w.width = int32_t(rng() % 5), w.height = 1 + int32_t(rng() % 5);
    w.cellSize = rng() % 2 ? 10.0f : 7.3f;
    static const float kLevels[] = {0.0f, 1.0f, 5.2f, 9.1f, 12.0f};
    w.lowest = kLevels[rng() % 5], w.highest = kLevels[rng() % 5], w.water = kLevels[rng() % 5];
    if (rng() % 2) w.lowest = 0.0f, w.highest = 12.0f;

    for (const char *name : {"NHAmbienceZoomRadiusCurve", "LotAmbienceZoomRadiusCurve"})
        if (rng() % 2) w.tuning.Text(name, rng() % 2 ? "0,10,1,20" : "0,5,0.5,3,1,2");
    if (rng() % 6 == 0) w.tuning.Float("NHAmbienceZoomRadiusCurve", 1.0f);
    if (rng() % 6) {
        std::string ids;
        for (uint32_t i = 0, n = rng() % 6; i < n; ++i) ids += (i ? ", layer" : "layer") + std::to_string(rng() % 20);
        w.tuning.Text("LayerIds", ids);
    }
    if (rng() % 2) w.tuning.Float("LotPartitionSize", 6.5f);
    if (rng() % 2) w.tuning.Float("NHPartitionSize", 33.25f);
    uint32_t bit = 1;
    for (const char *name : {"tree", "bush", "water", "big"}) w.constants.Uint(name, bit), bit <<= 3;
    w.constants.Text("odd", "text");

    for (unsigned i = 0; i < 4; ++i) {
        w.texts[i] = rng() % 4 ? RandomNames(rng) : "";
        gOwners[i][0] = P(gOwnerTable), gOwners[i][1] = 0x700 + i;
    }
    w.infoRefs = 1000;
    for (unsigned i = 0; i < kObjects; ++i) {
        FakeObject &object = w.objects[i];
        object.table = object.slots, object.index = i;
        object.inWorld = rng() % 6 != 0, object.hasInfo = rng() % 6 != 0;
        object.own = rng() % 5, object.semiGlobal = rng() % 5;
        object.fixed[0] = int32_t(rng() % 1000), object.fixed[1] = int32_t(rng() % 1000);
        object.level = int16_t(rng() % 7 - 2);
        object.slots[33] = reinterpret_cast<void *>(&ObjectFixed);
        object.slots[36] = reinterpret_cast<void *>(&ObjectLevel);
        object.slots[42] = reinterpret_cast<void *>(&ObjectPlace);
        object.slots[61] = reinterpret_cast<void *>(&ObjectInfo);
        gInfos[i] = {gInfoTable, &object};
        w.objectList.push_back(rng() % 8 ? &object : nullptr);
    }
    gInfoTable[1] = reinterpret_cast<void *>(&InfoAddRef);
    gInfoTable[2] = reinterpret_cast<void *>(&InfoRelease);
    gInfoTable[18] = reinterpret_cast<void *>(&InfoOwn);
    gInfoTable[70] = reinterpret_cast<void *>(&InfoSemiGlobal);
    gOwnerTable[11] = reinterpret_cast<void *>(&OwnerGroup);

    for (unsigned i = 0; i < kPlants; ++i) {
        w.plants[i] = {float(rng() % 50), float(rng() % 50), kLevels[rng() % 5]};
        w.plantTypes[i] = rng() % 4 ? 1 : 8;
    }
    w.lots = rng() % (kLots + 1);
    for (unsigned i = 0; i < kLots; ++i) {
        for (int32_t &edge : w.lotBounds[i]) edge = int32_t(rng() % 21) - 5;
        w.lotFlags[i] = rng() % 4 != 0;
    }

    F(kService).Set(5, "ddx", 0, &GetSystemService); // the out pointer
    F(kResources).Set(3, "xdx--", 0, &GetResource);  // the key is logged by content; the out pointer
    for (unsigned slot : {15u, 16u, 31u}) F(kRenderer).Set(slot, "x", 1); // a layer's face
    F(kRenderer).Set(30, "xd", 1);                                      // a layer's face
    Getter(F(kGlobals), 6, &NeighborhoodOf);
    Getter(F(kGlobals), 11, &TerrainOf);
    Getter(F(kGlobals), 12, &OccupantsOf);
    Getter(F(kGlobals), 26, &ObjectTableOf);
    Getter(F(kObjectTable), 31, &ObjectsOf);
    Obj &neighborhood = F(kNeighborhood);
    Getter(neighborhood, 50, &CellSize);
    Getter(neighborhood, 52, &Width);
    Getter(neighborhood, 53, &Height);
    neighborhood.Set(54, "", 0, &FirstLot);
    neighborhood.Set(55, "", 0, &NextLot);
    for (unsigned i = 0; i < kLots; ++i) Getter(F(kLot0 + i), 26, &LotFlag), Getter(F(kLot0 + i), 12, &LotBounds);
    Getter(F(kTerrain), 10, &CellHeight);
    Getter(F(kTerrain), 12, &HeightRange);
    Getter(F(kTerrain), 16, &WaterLevel);
    Getter(F(kTerrain), 17, &CellWater);
    F(kOccupants).Set(10, "xxx", 0, &FindOccupants); // logs the rectangle and the mask's byte; the vector to fill
    for (unsigned i = 0; i < kPlants; ++i) Getter(F(kPlant0 + i), 3, &PlantType), Getter(F(kPlant0 + i), 6, &PlantPosition);
    Obj &world = F(kWorld);
    Getter(world, 35, &WorldTerrain);
    Getter(world, 39, &WorldPartitions);
    Getter(world, 64, &Ground);
    Getter(world, 69, &InWorld);
    Getter(world, 81, &MinX);
    Getter(world, 82, &MinY);
    Getter(world, 83, &MaxX);
    Getter(world, 84, &MaxY);
    Getter(world, 87, &TileSize);
    Getter(world, 88, &MinLevel);
    Getter(world, 89, &MaxLevel);
    Getter(world, 95, &WallHeight);
    Getter(F(kWorldTerrain), 11, &SurfaceHeight);
    Getter(F(kPartitionManager), 80, &RoomAt);
}

// ---- a run ----
struct Loader {
    uint32_t rva;
    bool (System::*ours)();
};
constexpr Loader kLoaders[] = {
    {0x22515a, &System::LoadNodeConstants},   {0x2250a2, &System::LoadPrimitiveClassIds},
    {0x224ce3, &System::LoadLayers},          {0x223cb4, &System::SetupLotPartitions},
    {0x22418d, &System::SetupNeighborhoodPartitions}, {0x2232e1, &System::AddObjectNodes},
    {0x222d78, &System::AddTileNodes},        {0x22334d, &System::AddNeighborhoodNodes},
};

void LogString(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    for (char c : text.mString) b.push_back(uint8_t(c));
}

Blob Run(difftest::Context &ctx, const Loader &loader, bool ours, uint32_t seed)
{
    BuildWorld(seed);
    const difftest::AllocationCounter counter;
    const bool needsWorld = loader.rva == 0x2232e1 || loader.rva == 0x222d78;
    if (loader.rva == 0x2250a2) gWorld->hasResources = true;
    *GameAddress<void *>(svcfx::kAppCell) = gWorld->hasGlobals || needsWorld ? &F(kGlobals) : nullptr;
    *GameAddress<void *>(kWorldCell) = gWorld->hasWorld || needsWorld ? &F(kWorld) : nullptr;

    std::mt19937 rng(seed);
    FakeScene scene;
    void *const memory = ::operator new(System::kSize);
    std::memset(memory, 0xc5, System::kSize);
    if (ours) new (memory) System;
    else ctx.Original<void *(__thiscall *)(void *)>(0x2229db)(memory);
    auto *const system = static_cast<System *>(memory);
    system->AddRef();
    system->mScene.Assign(&scene);
    const bool loadsSets = loader.rva == 0x22515a || loader.rva == 0x2250a2 || loader.rva == 0x224ce3;
    if (!loadsSets) system->mTuning.Assign(&gWorld->tuning), system->mNodeConstants.Assign(&gWorld->constants);
    if (loader.rva == 0x2250a2 && rng() % 4 == 0) system->mPrimitiveClassIds.Assign(&gWorld->layer);
    if (rng() % 2) system->mRoomTileCounts[5] = 77;
    system->mLargestRoom = 1000.0f;

    Blob b;
    const uint32_t answer = ours ? (system->*loader.ours)() : ctx.Original<uint32_t(__thiscall *)(void *)>(loader.rva)(system);
    b.push_back(answer & 0xff);
    b.push_back(Bits(system->mLargestRoom));
    b.push_back(uint32_t(system->mRoomTileCounts.size()));
    for (const auto &[room, tiles] : system->mRoomTileCounts) b.push_back(room), b.push_back(tiles);
    LogString(b, system->mNeighborhoodRadiusCurve);
    LogString(b, system->mLotRadiusCurve);
    for (const auto &item : system->mRadiusCurve.v.items)
        if (system->mRadiusCurve.v.count)
            for (float f : {item.key, item.value}) b.push_back(Bits(f));
    const auto setOf = [](const cIGZPropertySetString *set) -> uint32_t {
        return !set ? 0 : set == &gWorld->tuning ? 1 : set == &gWorld->constants ? 2 : set == &gWorld->layer ? 3 : 0xbad;
    };
    for (const auto *set : {&system->mTuning, &system->mNodeConstants, &system->mPrimitiveClassIds}) b.push_back(setOf(set->Get()));
    b.push_back(uint32_t(system->mLayers.size()));
    for (const auto &layer : system->mLayers) {
        b.push_back(layer->AddRef()), layer->Release();
        for (uint32_t offset = 0x34; offset < 0x44; offset += 4) b.push_back(shape::Word(layer.Get(), offset)); // its key
    }
    const bool atEnd = system->mLayerCursor == system->mLayers.end() && system->mLayerEnd == system->mLayers.end();
    b.push_back(loader.rva == 0x224ce3 && (answer & 0xff) ? atEnd && system->mPartitionCursor == scene.mActive.end() &&
                                                                system->mPartitionEnd == scene.mActive.end()
                                                          : 2);
    scene.ReleaseNodes(b);
    b.push_back(system->Release());
    for (const FakeProperties *set : {&gWorld->tuning, &gWorld->constants, &gWorld->layerDefaults, &gWorld->layer}) b.push_back(uint32_t(set->mRefs));
    b.push_back(uint32_t(scene.mRefs)), b.push_back(uint32_t(gWorld->infoRefs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(b);
    b.push_back(uint32_t(counter.Blocks()));
    return b;
}

} // namespace

DIFF_TEST(AudioAmbienceScene_Loaders, 0x224ce3)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kService));
    globals.Set(kFrameworkCache, &F(kService));
    globals.Set(0x10f51b4, &F(kRenderer));
    globals.SetWord(svcfx::kAppCell, 0);
    globals.SetWord(kWorldCell, 0);
    for (const auto &[cell, word] : {std::pair{0x10cc540u, 0x540u}, {0x10cc548u, 0x548u}, {0x10cc550u, 0x550u}, {0x10cc690u, 0xdefu}})
        globals.SetWord(cell, word), globals.SetWord(cell + 4, word + 0x1000);
    LogCapture log;
    shape::StandIn onGround(0x7dd660, &worldmath::TileCentreOnGround, &StandTileOnGround);
    shape::StandIn height(0x7dddc0, &worldmath::WithGroundHeight, &StandGroundHeight);
    shape::StandIn fixed(0x7dcc00, &worldmath::FixedToPosition, &StandFixed);
    shape::StandIn road(0x7e1420, &worldheights::IsPointInLotRoadZone, &StandRoadZone);
    shape::StandIn above(0x7e2400, &worldheights::AnyCornerAboveGround, &StandAboveGround);
    shape::StandIn text(0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                        &StandText);
    for (uint32_t seed = 1; seed <= 1000; ++seed) {
        for (const Loader &loader : kLoaders) {
            Blob results[2];
            for (int side = 0; side < 2; ++side) results[side] = Run(ctx, loader, side == 1, seed);
            if (!svcfx::Same(ctx, results[0], results[1], "AudioAmbienceScene_Loaders", seed)) return ctx.Fail("  in %#x", loader.rva);
        }
    }
    gWorld.reset();
}

// The null check of GetObjectNodeNames, whose one caller has made it already.
DIFF_TEST(AudioAmbienceScene_NoObject, 0x224646)
{
    svcfx::AllocatorScope allocator;
    System system;
    cRZString names[2] = {cRZString("before"), cRZString("before")};
    const uint32_t answers[2] = {
        ctx.Original<uint32_t(__thiscall *)(void *, void *, cRZString *)>(0x224646)(&system, nullptr, &names[0]) & 0xff,
        system.GetObjectNodeNames(nullptr, &names[1])};
    ++ctx.cases;
    if (answers[0] != answers[1] || names[0].mString != names[1].mString) ctx.Fail("%u, ours %u", answers[0], answers[1]);
}
