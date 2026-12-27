// nTSSG::cFloorManager: see the header.
#include "sg/cFloorManager.h"

#include "game/original.h"
#include "gz/cGZAny.h"   // AnyBoolean
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "misc/UtilitiesE.h"         // GetMaterialParserCached, GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGNodeInterfaces.h"    // cRigidTransform
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cFloor.h"
#include "sg/cFloorColorGrid.h" // DiffusionTile
#include "sg/cFloorGeometryNode.h" // FloorTileMask
#include "sg/cIViewerRefNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialIterators.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"
#include "sg/cSceneManager.h"
#include "sg/cTerrain.h" // nTSSG::cITerrain
#include "sg/cWorldCurvedPoolQueries.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"   // DividesRoomKind1
#include "world/WorldHeights.h"   // WithLevelAboveGround
#include "ifaces/cTSObject.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h" // StructureNear
#include "world/WorldTileMath.h"  // TileQuadrant
#include "world/WorldTileRects.h" // SegmentToQuadrants
#include "world/cPartitionManager.h"
#include "world/cRoomManager.h" // QuadrantList

#include <cstring>
#include <new>

namespace nTSSG {

static_assert(sizeof(cFloorManager) == cFloorManager::kSize, "floor manager size");
static_assert(offsetof(cFloorManager, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cFloorManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cFloorManager, mSystem) == 0x14, "mSystem");
static_assert(offsetof(cFloorManager, mFloors) == 0x18, "mFloors");
static_assert(offsetof(cFloorManager, mTerrain) == 0x2c, "mTerrain");
static_assert(offsetof(cFloorManager, mLoaded) == 0x30, "mLoaded");
static_assert(offsetof(cFloorManager, mGridShown) == 0x31, "mGridShown");
static_assert(offsetof(cFloorManager, mRebuildTiles) == 0x34, "mRebuildTiles");
static_assert(offsetof(cFloorManager, mRebuildCorners) == 0x3c, "mRebuildCorners");
static_assert(offsetof(cFloorManager, mWaterOffsetLevel) == 0x44, "mWaterOffsetLevel");
static_assert(offsetof(cFloorManager, mWaterOffsetSet) == 0x48, "mWaterOffsetSet");
static_assert(offsetof(cFloorManager, mFloorPatterns) == 0x4c, "mFloorPatterns");
static_assert(offsetof(cFloorManager, mCeilingRotations) == 0x64, "mCeilingRotations");
static_assert(offsetof(cFloorManager, mDirty) == 0x6c, "mDirty");
static_assert(offsetof(cFloorManager, mCeilingsAbove) == 0x74, "mCeilingsAbove");
static_assert(offsetof(cFloorManager, mIncludeCeilings) == 0x75, "mIncludeCeilings");
static_assert(offsetof(cFloorManager, mCeilingsPending) == 0x76, "mCeilingsPending");
static_assert(sizeof(DiffusionTile) == sizeof(FloorTileMask), "a diffusion tile is a floor tile mask");

namespace {
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using worlditer::TileBoxIterator;
using worlditer::TileCoord;
using worlditer::TileCoordQuadrant;

constexpr uint32_t kUnknownIid = 1;

// The messages subscribed (the world database's, the room manager's and the lot view's).
constexpr uint32_t kMsgRoomChanged = 0x2b4d18fb;       // a room's tiles (GetData1 the room)
constexpr uint32_t kMsgRoomAboveChanged = 0xac2a4f4e;  // the tiles above a room
constexpr uint32_t kMsgFloorPattern = 0x2b4cf327;      // cFloorPatternChange
constexpr uint32_t kMsgFloorElevation = 0xab4cf0b5;    // cFloorElevationChange
constexpr uint32_t kMsgFloorVisibility = 0x2b4cf334;   // cFloorVisibilityChange
constexpr uint32_t kMsgCeilingPattern = 0xd4c00c9b;    // cFloorPatternChange (the ceiling side)
constexpr uint32_t kMsgSupportChangedA = 0x6c7063af;   // cSupportChanged
constexpr uint32_t kMsgSupportChangedB = 0x2c706877;   // cSupportChanged
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;         // cWallAddSpec
constexpr uint32_t kMsgWallRemoved = 0x2b4cf319;       // cWallRemoveSpec
constexpr uint32_t kMsgPoolAdded = 0xec910cbc;         // GetData1 the curved pool
constexpr uint32_t kMsgPoolRemoved = 0xec910cc2;
constexpr uint32_t kMsgIncludeCeilings = 0xe0;         // GetData1 1: ceilings included

// The settings watched (the property manager's keys, each with its own message type).
constexpr uint32_t kPropertyManagerService = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269; // the manager's string-keyed set face
constexpr uint32_t kSettingFloorGrid = 0x4c02f3fc;
constexpr uint32_t kSettingReflection = 0xec324b29;
constexpr uint32_t kSettingIncludeCeilings = 0x8aeafa7a;
constexpr const char *kFloorGridKey = "showFloorGrid";
constexpr const char *kReflectionKey = "reflectionWithExtraViewer";
constexpr const char *kIncludeCeilingsKey = "includeCeilings";

// The water canvas materials (the floor grid) and the empty tile's shader.
constexpr const char *kGridBlack = "floorgridblack";
constexpr const char *kGridLocalBlack = "floorlocalgridblack";
constexpr const char *kGridWhite = "floorgridwhite";
constexpr const char *kGridWhiteActive = "floorgridwhiteactivelevel";
constexpr const char *kEmptyTileShader = "tileshaderempty";

constexpr float kWaterOffsetAway = -1000.0f; // where ResetWaterOffset moves the canvas
constexpr uint32_t kCeilingBoundMask = 0x60000000;
constexpr int8_t kWholeTile = 0xf;

nTSWorld::cIWorldDB *World() { return worldsvc::CachedWorldDB(); }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
// The terrain (held as its unknown): its tile triangles under the ground floor. The static_cast is sound: the system
// acquires the terrain by cITerrain::kIid (AcquireAndInit, cTSSGSystemInit.cpp).
nTSSG::cITerrain *Tiles(const cRZAutoRefCount<cIGZUnknown> &terrain) { return static_cast<nTSSG::cITerrain *>(terrain.Get()); }

// The scene graph system's scene manager, held for the call.
// The scene graph system, seen through one of its faces (the system is held as its unknown).
template <class Face> Face *SystemAs(const cRZAutoRefCount<cIGZUnknown> &system)
{
    return static_cast<Face *>(static_cast<void *>(system.Get()));
}

cRZAutoRefCount<cISceneManager> SceneOf(const cRZAutoRefCount<cIGZUnknown> &system)
{
    return cRZAutoRefCount<cISceneManager>(SystemAs<cITSSGSystemSceneManager>(system)->GetSceneManager());
}

WorldTile ToTile(const TileCoordQuadrant &q) { return WorldTile{q.x, q.y, q.level, static_cast<int8_t>(q.quadrant), {}}; }
WorldTile ToTile(const TileCoord &c, int8_t segments) { return WorldTile{c.x, c.y, c.level, segments, {}}; }
TileCoord CellOf(const WorldTile &t) { return TileCoord{t.x, t.y, t.level}; }

// Two pattern names are the same: both none, or equal ignoring case.
bool SameName(const char *a, const char *b)
{
    if (!a || !b) return a == b;
    return _stricmp(a, b) == 0;
}

// A framework service, held.
template <class T> cRZAutoRefCount<T> Service(uint32_t service, uint32_t iid)
{
    cRZAutoRefCount<T> out;
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(service, iid, out.AsPPVoid());
    return out;
}
cRZAutoRefCount<cIGZPropertyManagerString> PropertyManager()
{
    return Service<cIGZPropertyManagerString>(kPropertyManagerService, cIGZPropertyManagerString::kIid);
}
cRZAutoRefCount<cIGZPropertySetString> Settings()
{
    return Service<cIGZPropertySetString>(kPropertyManagerService, kSettingsIid);
}

// A new floor from the COM director.
cRZAutoRefCount<cIFloor> NewFloor()
{
    cRZAutoRefCount<cIFloor> floor;
    GZCOM()->GetClassObject(cFloor::kClassId, cIFloor::kIid, floor.AsPPVoid());
    return floor;
}
} // namespace

// ---- lifetime ----

cFloorManager::cFloorManager()
{
    mMessageIds.insert(kMsgRoomChanged);
    mMessageIds.insert(kMsgRoomAboveChanged);
    mMessageIds.insert(kMsgFloorPattern);
    mMessageIds.insert(kMsgFloorElevation);
    mMessageIds.insert(kMsgFloorVisibility);
    mMessageIds.insert(kMsgCeilingPattern);
    mMessageIds.insert(kMsgSupportChangedA);
    mMessageIds.insert(kMsgSupportChangedB);
    mMessageIds.insert(kMsgWallAdded);
    mMessageIds.insert(kMsgWallRemoved);
    mMessageIds.insert(kMsgPoolAdded);
    mMessageIds.insert(kMsgPoolRemoved);
    mMessageIds.insert(kMsgIncludeCeilings);
    mSystem = static_cast<cIGZUnknown *>(GetCachedStateService());
}

cFloorManager::~cFloorManager() noexcept { mFloors.clear(); }

cFloorManager *__cdecl cFloorManager::Create() { return new cFloorManager; }

cFloorManager *__fastcall cFloorManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cFloorManager;
}

uint32_t __cdecl FloorManagerClassId() { return cFloorManager::kClassId; }

const char *__cdecl FloorManagerPatternMaterial(const char *const *name) { return FloorPatternMaterial(name); }

bool cFloorManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kUnknownIid || iid == cIFloorManager::kIid) {
        *out = static_cast<cIFloorManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cFloorManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cFloorManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    // Tentative precondition (0x30f090, not yet in db/): the property manager service is registered before Init runs.
    const cRZAutoRefCount<cIGZPropertyManagerString> settings = PropertyManager();
    const GZServiceString floorGrid(kFloorGridKey);
    settings->AddNotification(target, kSettingFloorGrid, &floorGrid, nullptr);
    const GZServiceString reflectionKey(kReflectionKey);
    gz::AnyBoolean reflection(1);
    settings->AddNotification(target, kSettingReflection, &reflectionKey, &reflection);
    const GZServiceString includeCeilings(kIncludeCeilingsKey);
    settings->AddNotification(target, kSettingIncludeCeilings, &includeCeilings, nullptr);
    return true;
}

bool cFloorManager::Shutdown()
{
    mTerrain = nullptr;
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    const cRZAutoRefCount<cIGZPropertyManagerString> settings = PropertyManager();
    const GZServiceString floorGrid(kFloorGridKey);
    settings->RemoveNotification(target, kSettingFloorGrid, &floorGrid);
    const GZServiceString reflection(kReflectionKey);
    settings->RemoveNotification(target, kSettingReflection, &reflection);
    const GZServiceString includeCeilings(kIncludeCeilingsKey);
    settings->RemoveNotification(target, kSettingIncludeCeilings, &includeCeilings);
    mWaterOffsetSet = false;
    return true;
}

// ---- the floors ----

void cFloorManager::Load(int32_t width, int32_t height)
{
    nTSWorld::cIWorldDB *const world = World();
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t level = world->GetMinLevel(); level <= maxLevel; ++level) {
        const cRZAutoRefCount<cIFloor> floor = NewFloor();
        floor->Init(width, height, level);
        mFloors.push_back(floor);
        floor->SetWaterCanvasMaterial(level == 0 ? kGridBlack : kGridWhite);
    }
    mTerrain = SystemAs<cITSSGSystemTerrain>(mSystem)->GetTerrain();
    AddFloorsToFrames();
    mLoaded = true;
}

void cFloorManager::AddFloorsToFrames()
{
    const cRZAutoRefCount<cISceneManager> scene = SceneOf(mSystem);
    const int32_t first = scene->FirstFrame();
    const int32_t last = scene->LastFrame();
    uint32_t i = 0;
    for (int32_t frame = first; frame <= last; ++frame, ++i) {
        scene->AddNodeToFrame(mFloors[i]->GetNode(), frame);
    }
}

void cFloorManager::RemoveFloorsFromFrames()
{
    const cRZAutoRefCount<cISceneManager> scene = SceneOf(mSystem);
    const int32_t first = scene->FirstFrame();
    const int32_t last = scene->LastFrame();
    for (uint32_t i = 0; i < mFloors.size(); ++i) {
        const int32_t frame = first + static_cast<int32_t>(i);
        if (frame <= last) scene->RemoveNodeFromFrame(mFloors[i]->GetNode(), frame);
    }
}

void cFloorManager::AddFloorLevel(bool back, int32_t level, int32_t width, int32_t height)
{
    const cRZAutoRefCount<cIFloor> floor = NewFloor();
    floor->Init(width, height, level);
    if (back) {
        mFloors.push_back(floor);
    } else {
        mFloors.push_front(floor);
    }
    floor->SetWaterCanvasMaterial(kGridWhite);
    floor->ShowWaterCanvas(mGridShown);
    // The scene manager is not held here.
    SystemAs<cITSSGSystemSceneManager>(mSystem)->GetSceneManager()->AddNodeToFrame(floor->GetNode(), level);
    RebuildLevel(level);
}

void cFloorManager::RemoveFloorLevel(bool back)
{
    if (back) {
        mFloors.pop_back();
    } else {
        mFloors.pop_front();
    }
}

void cFloorManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    nTSWorld::cIWorldDB *const world = World();
    const int32_t width = world->GetWidth();
    const int32_t height = world->GetHeight();
    const int32_t first = mFloors.empty() ? 0 : mFloors.front()->GetLevel();
    const int32_t last = mFloors.empty() ? 0 : mFloors.back()->GetLevel();
    if (last == maxLevel && first == minLevel) return;

    // ORIGINAL-BUG: queued tiles and cells on a level removed here stay queued; the next Update hands them to
    // GetFloor, gets null and calls through it. The game's per-frame Update drains the queues first.
    const int32_t below = minLevel - first;
    if (below < 0) {
        for (int32_t i = 1; i <= -below; ++i) AddFloorLevel(false, first - i, width, height);
    } else {
        for (int32_t i = 0; i < below; ++i) RemoveFloorLevel(false);
    }
    const int32_t above = maxLevel - last;
    if (above > 0) {
        for (int32_t i = 1; i <= above; ++i) AddFloorLevel(true, last + i, width, height);
    } else {
        for (int32_t i = 0; i < -above; ++i) RemoveFloorLevel(true);
    }
}

cIFloor *cFloorManager::GetFloor(int32_t level)
{
    nTSWorld::cIWorldDB *const world = World();
    const uint32_t index = static_cast<uint32_t>(level - world->GetMinLevel());
    world->GetMaxLevel(); // asked, not used
    return index < mFloors.size() ? mFloors[index].Get() : nullptr;
}

void cFloorManager::Clear()
{
    Update();
    if (!mFloors.empty()) {
        RemoveFloorsFromFrames();
        for (const cRZAutoRefCount<cIFloor> &floor : mFloors) floor->Shutdown();
        mFloors.clear();
        mTerrain = nullptr;
        mLoaded = false;
    }
    mWaterOffsetSet = false;
}

void cFloorManager::Update()
{
    if (!mLoaded) return;
    FlushDirtyTiles();
    FlushRebuildCells();
    UpdateCeilings();
    for (const cRZAutoRefCount<cIFloor> &floor : mFloors) floor->Update();
}

// ---- the grid and the water canvas ----

void cFloorManager::ShowActiveLevel(int32_t level)
{
    nTSWorld::cIWorldDB *const world = World();
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t i = world->GetMinLevel(); i <= maxLevel; ++i) {
        if (i == 0) continue;
        if (cIFloor *const floor = GetFloor(i)) floor->SetWaterCanvasMaterial(i == level ? kGridWhiteActive : kGridWhite);
    }
}

void cFloorManager::ShowGrid(bool show, bool local, float scale)
{
    cITSMainToolbar *const toolbar = Toolbar();
    nTSWorld::cIWorldDB *const world = World();
    if (!toolbar || !world) return;
    const int32_t active = toolbar->Level();
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t level = world->GetMinLevel(); level <= maxLevel; ++level) {
        cIFloor *const floor = GetFloor(level);
        if (!floor) continue;
        const char *material = nullptr;
        if (show) {
            if (level < 1) {
                material = local ? kGridLocalBlack : kGridBlack;
            } else {
                material = level == active ? kGridWhiteActive : kGridWhite;
            }
        }
        floor->SetWaterCanvasMaterial(material);
        floor->SetWaterCanvasScale(scale);
        floor->ShowWaterCanvas(show);
    }
    mGridShown = show;
}

void cFloorManager::SetWaterOffset(const WaterOffsetPoint *point)
{
    if (mWaterOffsetSet && point->level != mWaterOffsetLevel) ResetWaterOffset();
    if (cIFloor *const floor = GetFloor(point->level)) floor->SetWaterCanvasOffset(point->x, point->y);
    mWaterOffsetLevel = point->level;
    mWaterOffsetSet = true;
}

void cFloorManager::ResetWaterOffset()
{
    if (!mWaterOffsetSet) return;
    if (cIFloor *const floor = GetFloor(mWaterOffsetLevel)) floor->SetWaterCanvasOffset(kWaterOffsetAway, kWaterOffsetAway);
    mWaterOffsetSet = false;
}

// ---- ceilings ----

bool cFloorManager::IsCameraAboveLevel(int32_t level)
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    nGZSceneGraph::cIViewerRefNode *const viewer = system->GetSceneManager()->GetViewer();
    nGZSceneGraph::cRigidTransform view;
    const nGZSceneGraph::cRigidTransform *const placed = viewer->GetView(&view, 0);
    const float position[3] = {placed->Translation()[0], placed->Translation()[1], placed->Translation()[2]};
    nTSWorld::WorldPoint cell{};
    worldheights::WithLevelAboveGround(&cell, position);
    return cell.level > level;
}

void cFloorManager::ShowCeilings(bool show)
{
    mIncludeCeilings = show;
    nTSWorld::cIWorldDB *const world = World();
    static_cast<cISceneManager *>(GetCachedSceneManager())->SetBlendFrames(show);
    if (!world) return;
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t level = world->GetMinLevel(); level <= maxLevel; ++level) cFloorManager::ShowLevelCeiling(level, show);
}

void cFloorManager::ShowLevelCeiling(int32_t level, bool show)
{
    if (cIFloor *const floor = GetFloor(level)) floor->ShowCeiling(show);
    const cRZAutoRefCount<cISceneManager> scene = SceneOf(mSystem);
    // The original writes the frame's flag back as it read it (0x310630): `show` reaches only the floor.
    scene->SetFrameFlag(level, scene->FrameFlag(level));
}

void cFloorManager::HideLevelCeiling(int32_t level, bool hide)
{
    if (cIFloor *const floor = GetFloor(level)) floor->ShowCeiling(!hide);
    const cRZAutoRefCount<cISceneManager> scene = SceneOf(mSystem);
    scene->SetFrameBoundFlag(level, !hide, kCeilingBoundMask);
}

void cFloorManager::UpdateCeilings()
{
    nTSWorld::cIWorldDB *const world = World();
    const int32_t maxLevel = world->GetMaxLevel();
    world->GetMinLevel(); // asked, not used
    if (mCeilingsPending) {
        mCeilingsPending = false;
        const cRZAutoRefCount<cIGZPropertySetString> settings = Settings();
        gz::AnyBoolean value(0);
        const GZServiceString key(kIncludeCeilingsKey);
        // Tentative precondition (0x310f60, not yet in db/): the property manager service is registered before UpdateCeilings runs.
        settings->GetPropertyValue(&key, &value);
        ShowCeilings(value.mValue != 0);
    }
    if (mIncludeCeilings) {
        const int32_t level = Toolbar()->Level() + 1;
        if (level <= maxLevel) {
            const bool above = IsCameraAboveLevel(level);
            mCeilingsAbove = above;
            HideLevelCeiling(level, above);
        }
    }
}

// ---- patterns and tiles ----

void cFloorManager::SetFloorPattern(const char *const *name, const WorldTile *tile, uint16_t rotation)
{
    if (!mLoaded) return;
    mFloorPatterns[*tile] = *name;
    mFloorRotations[*tile] = rotation;
    mDirty.insert(*tile);
}

void cFloorManager::SetCeilingPattern(const char *const *name, const WorldTile *tile, uint16_t rotation)
{
    if (!mLoaded) return;
    mCeilingPatterns[*tile] = *name;
    mCeilingRotations[*tile] = rotation;
    mDirty.insert(*tile);
}

void cFloorManager::MarkTilesChanged(const std::vector<DiffusionTile> *tiles)
{
    std::map<int32_t, std::vector<FloorTileMask>> levels;
    for (const DiffusionTile &entry : *tiles) {
        FloorTileMask tile;
        std::memcpy(&tile, &entry, sizeof tile);
        if (levels.find(tile.level) == levels.end()) levels[tile.level] = {};
        levels[tile.level].push_back(FloorTileMask{tile.x, tile.y, tile.level, tile.mask, {}});
    }
    // ORIGINAL-BUG (0x30f570): GetFloor is not checked for null if a diffusion tile lies outside loaded levels.
    for (const auto &level : levels) GetFloor(level.first)->MarkTilesChanged(&level.second);
}

bool cFloorManager::IsEmptyPool(const char *const *name, const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const world = World();
    const bool open = Toolbar()->AreTilesUnlocked() || !world->GetByteTile(tile);
    return open && SameName(*name, world->GetEmptyPatternName().text);
}

void cFloorManager::SetEmptyTile(cIFloor *floor, const WorldTile *tile, uint16_t rotation, void *object)
{
    if (worldstructure::StructureNear(tile, static_cast<ifaces::cTSObject *>(object))) {
        const WorldName empty = World()->GetEmptyPatternName();
        floor->SetTile(kEmptyTileShader, kEmptyTileShader, rotation, rotation, tile, IsEmptyPool(&empty.text, tile));
    } else {
        floor->RemoveTile(tile);
    }
}

void cFloorManager::ApplyTile(const WorldTile *tile, const char *const *floorPattern, const uint16_t *floorRotation,
                              const char *const *ceilingPattern, const uint16_t *ceilingRotation, bool pool,
                              void *object)
{
    if (!mLoaded) return;
    const cRZAutoRefCount<cIFloor> floor(GetFloor(tile->level));
    const char *const floorMaterial = FloorManagerPatternMaterial(floorPattern);
    const char *const ceilingMaterial = tile->level < 1 ? kEmptyTileShader : FloorManagerPatternMaterial(ceilingPattern);
    if (floorMaterial && ceilingMaterial) {
        floor->SetTile(floorMaterial, ceilingMaterial, *floorRotation, *ceilingRotation, tile, pool);
    } else {
        SetEmptyTile(floor.Get(), tile, *floorRotation, object);
    }
}

void cFloorManager::UpdateTile(const WorldTile *tile, const char *const *floorPattern, const uint16_t *floorRotation,
                               const char *const *ceilingPattern, const uint16_t *ceilingRotation, void *object)
{
    nTSWorld::cIWorldDB *const world = World();
    const char *floorName = nullptr;
    const char *ceilingName = nullptr;
    const bool visible = world->GetFloorVisibility(tile, nullptr);
    const bool hasFloor = !SameName(*floorPattern, world->GetEmptyPatternName().text);
    const bool hasCeiling = !SameName(*ceilingPattern, world->GetEmptyPatternName().text);
    if (visible) {
        if (hasFloor) floorName = *floorPattern;
        if (hasCeiling) ceilingName = *ceilingPattern;
    }
    const bool pool = IsEmptyPool(floorPattern, tile);
    const worldmath::TileQuadrant quadrant{tile->x, tile->y, tile->level, static_cast<uint8_t>(tile->segments)};
    const bool keepGround = worldheights::IsDeckFoundationKind4Tile(&quadrant);
    ApplyTile(tile, &floorName, floorRotation, &ceilingName, ceilingRotation, pool, object);
    if (tile->level != 0) return;
    if (visible && (!hasFloor || keepGround)) {
        Tiles(mTerrain)->UpdateTileTriangles(tile);
    } else {
        Tiles(mTerrain)->ClearTileTriangles(tile);
    }
}

void cFloorManager::RefreshTile(const WorldTile *tile, void *object)
{
    nTSWorld::cIWorldDB *const world = World();
    for (int32_t i = 0; i < 4; ++i) {
        const int8_t quadrant = static_cast<int8_t>(1 << i);
        if (!(tile->segments & quadrant)) continue;
        const WorldTile part{tile->x, tile->y, tile->level, quadrant, {}};
        const WorldName floorName = world->GetFloorPatternName(&part);
        const uint16_t floorRotation = static_cast<uint16_t>(world->GetFloorRotation(&part));
        const WorldName ceilingName = world->GetFloorPatternNameB(&part);
        const uint16_t ceilingRotation = static_cast<uint16_t>(world->GetFloorRotationB(&part));
        UpdateTile(&part, &floorName.text, &floorRotation, &ceilingName.text, &ceilingRotation, object);
    }
}

void cFloorManager::RefreshAll()
{
    TileBoxIterator it;
    it.ConstructAllQuadrants(nullptr);
    while (!it.Done()) {
        TileCoordQuadrant q;
        it.GetQuadrant(&q);
        const WorldTile tile = ToTile(q);
        RefreshTile(&tile, nullptr);
        it.NextQuadrant();
    }
}

void cFloorManager::RefreshNeighbours(const WorldTile *tile, void *object)
{
    nTSWorld::cIWorldDB *const world = World();
    for (int32_t x = tile->x - 1; x <= tile->x + 1; ++x) {
        for (int32_t y = tile->y - 1; y <= tile->y + 1; ++y) {
            if (x == tile->x && y == tile->y) continue;
            const WorldTile beside{x, y, tile->level, kWholeTile, {}};
            if (world->IsInside(&beside)) RefreshTile(&beside, object);
        }
    }
}

void cFloorManager::RefreshRoom(const uint16_t *id, int32_t above)
{
    nTSWorld::cIWorldDB *const world = World();
    nTSWorld::QuadrantList tiles;
    static_cast<nTSWorld::cIPartitionManager *>(world->GetPartitions())
        ->GetTiles(static_cast<int16_t>(*id), &tiles, above);
    const int32_t maxLevel = world->GetMaxLevel();
    for (const worldmath::TileQuadrant &q : tiles) {
        WorldTile tile{q.x, q.y, q.level, static_cast<int8_t>(q.quadrant), {}};
        if (above == 1) {
            if (tile.level < maxLevel) {
                ++tile.level;
                RefreshTile(&tile, nullptr);
            }
        } else {
            RefreshTile(&tile, nullptr);
        }
    }
}

void cFloorManager::RebuildLevel(int32_t level)
{
    nTSWorld::cIWorldDB *const world = World();
    TileBoxIterator quadrants;
    quadrants.ConstructLevelQuadrants(level, nullptr);
    while (!quadrants.Done()) {
        TileCoordQuadrant q;
        quadrants.GetQuadrant(&q);
        const WorldTile tile = ToTile(q);
        const WorldName floorName = world->GetFloorPatternName(&tile);
        const WorldName ceilingName = world->GetFloorPatternNameB(&tile);
        const uint16_t floorRotation = static_cast<uint16_t>(world->GetFloorRotation(&tile));
        const uint16_t ceilingRotation = static_cast<uint16_t>(world->GetFloorRotationB(&tile));
        const char *floorArg = world->GetEmptyPatternName().text;
        const char *ceilingArg = floorArg;
        const bool visible = world->GetFloorVisibility(&tile, nullptr);
        const bool pool = IsEmptyPool(&floorName.text, &tile);
        const bool hasFloor = !SameName(floorName.text, world->GetEmptyPatternName().text);
        if (visible) {
            floorArg = floorName.text;
            ceilingArg = ceilingName.text;
        }
        ApplyTile(&tile, &floorArg, &floorRotation, &ceilingArg, &ceilingRotation, pool, nullptr);
        if (tile.level == 0 && (!visible || hasFloor)) Tiles(mTerrain)->ClearTileTriangles(&tile);
        quadrants.NextQuadrant();
    }

    TileBoxIterator corners;
    corners.ConstructLevelCorners(level, nullptr);
    while (!corners.Done()) {
        TileCoord c;
        corners.Get(&c);
        const WorldTile corner = ToTile(c, 0);
        const float height = world->GetElevation(&corner);
        GetFloor(level)->SetCornerHeight(c.x, c.y, height);
        corners.Next();
    }
}

void cFloorManager::RebuildAll()
{
    nTSWorld::cIWorldDB *const world = World();
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t level = world->GetMinLevel(); level <= maxLevel; ++level) RebuildLevel(level);
    mCeilingsPending = true;
    Update();
}

void cFloorManager::QueueTileRebuild(const TileCoord *tile) { mRebuildTiles.insert(*tile); }

void cFloorManager::QueueCornerRebuild(const TileCoord *corner) { mRebuildCorners.insert(*corner); }

void cFloorManager::FlushRebuildCells()
{
    if ((mRebuildTiles.empty() && mRebuildCorners.empty()) || !mLoaded) return;
    nTSWorld::cIWorldDB *const world = World();
    std::set<TileCoord, FloorCellLess> cells;
    for (const TileCoord &t : mRebuildTiles) {
        const TileCoord lo{t.x - 1, t.y - 1, t.level};
        const TileCoord hi{t.x + 1, t.y + 1, t.level};
        TileBoxIterator box;
        box.Construct(&lo, &hi);
        while (!box.Done()) {
            TileCoord c;
            box.Get(&c);
            const WorldTile cell = ToTile(c, 0);
            if (world->IsInside(&cell)) cells.insert(c);
            box.Next();
        }
    }
    for (const TileCoord &corner : mRebuildCorners) {
        for (worlditer::TileEdgeIterator edges{0, corner}; edges.index < 4; ++edges.index) {
            TileCoordQuadrant q;
            edges.Get(&q);
            const WorldTile cell = ToTile(TileCoord{q.x, q.y, q.level}, 0);
            if (world->IsInside(&cell)) cells.insert(TileCoord{q.x, q.y, q.level});
        }
    }
    for (const TileCoord &c : cells) {
        const WorldTile tile = ToTile(c, kWholeTile);
        RefreshTile(&tile, nullptr);
    }
    mRebuildTiles.clear();
    mRebuildCorners.clear();
}

void cFloorManager::FlushDirtyTiles()
{
    nTSWorld::cIWorldDB *const world = World();
    for (const WorldTile &tile : mDirty) {
        const char *floorPattern = mFloorPatterns[tile];
        uint16_t floorRotation = mFloorRotations[tile];
        const char *ceilingPattern = mCeilingPatterns[tile];
        uint16_t ceilingRotation = mCeilingRotations[tile];
        const bool hasCeiling = !SameName(ceilingPattern, world->GetEmptyPatternName().text);
        const bool hasFloor = !SameName(floorPattern, world->GetEmptyPatternName().text);
        if (hasCeiling && !hasFloor) {
            // Only the ceiling changed: the floor side comes from the world (its default where it has none).
            floorPattern = world->GetFloorPatternName(&tile).text;
            if (SameName(floorPattern, world->GetEmptyPatternName().text)) floorPattern = world->GetDefaultPatternName().text;
            floorRotation = 1;
        } else if (!hasCeiling && hasFloor) {
            ceilingPattern = world->GetFloorPatternNameB(&tile).text;
            if (SameName(ceilingPattern, world->GetEmptyPatternName().text)) {
                ceilingPattern = world->GetUnderlayPatternName().text;
            }
            ceilingRotation = 1;
        }
        UpdateTile(&tile, &floorPattern, &floorRotation, &ceilingPattern, &ceilingRotation, nullptr);
    }
    mFloorPatterns.clear();
    mFloorRotations.clear();
    mCeilingPatterns.clear();
    mCeilingRotations.clear();
    mDirty.clear();
}

// ---- messages ----

bool cFloorManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    const uint32_t type = data->GetType();

    // The settings, answered loaded or not.
    if (type == kSettingFloorGrid) {
        if (data->HasData2()) ShowGrid(static_cast<gz::AnyBoolean *>(data->GetVoid2())->mValue != 0, false, 0.0f);
        return true;
    }
    if (type == kSettingIncludeCeilings) {
        mCeilingsPending = true;
    } else if (type == kSettingReflection) {
        if (data->HasData2() && data->GetVoid2()) {
            const bool shown = static_cast<gz::AnyBoolean *>(data->GetVoid2())->mValue != 0;
            SetReflectionFloorsEnabled(shown);
            for (const cRZAutoRefCount<cIFloor> &floor : mFloors) floor->ShowReflection(shown);
        }
    }
    if (!mLoaded) return true;

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    switch (type) {
    case kMsgSupportChangedA:
    case kMsgSupportChangedB: {
        cRZAutoRefCount<nTSWorld::cSupportChanged> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cSupportChanged::kIid, change.AsPPVoid());
        const WorldTile tile{change->mX, change->mY, change->mLevel, static_cast<int8_t>(change->mSegments), {}};
        if (world->IsInterior(&tile)) {
            void *const object = TSGlobals()->GetObjectTable()->FindObject(change->mObjectId);
            RefreshTile(&tile, object);
            RefreshNeighbours(&tile, object);
        }
        break;
    }
    case kMsgFloorPattern:
    case kMsgCeilingPattern: {
        cRZAutoRefCount<nTSWorld::cFloorPatternChange> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cFloorPatternChange::kIid, change.AsPPVoid());
        const WorldTile &tile = change->mTile;
        if (type == kMsgFloorPattern) {
            SetFloorPattern(&change->mName, &tile, static_cast<uint16_t>(world->GetFloorRotation(&tile)));
        } else {
            SetCeilingPattern(&change->mName, &tile, static_cast<uint16_t>(world->GetFloorRotationB(&tile)));
        }
        const TileCoord cell = CellOf(tile);
        QueueTileRebuild(&cell);
        break;
    }
    case kMsgIncludeCeilings: {
        const cRZAutoRefCount<cIGZPropertySetString> settings = Settings();
        gz::AnyBoolean value(data->GetData1() == 1);
        const GZServiceString key(kIncludeCeilingsKey);
        settings->SetProperty(&key, &value);
        break;
    }
    case kMsgWallAdded:
    case kMsgWallRemoved: {
        uint32_t id;
        worldstructure::WallSegment segment;
        if (type == kMsgWallAdded) {
            cRZAutoRefCount<nTSWorld::cWallAddSpec> spec;
            data->GetIGZUnknown()->QueryInterface(nTSWorld::cWallAddSpec::kIid, spec.AsPPVoid());
            segment = spec->mSegment;
            id = spec->mId;
        } else {
            cRZAutoRefCount<nTSWorld::cWallRemoveSpec> spec;
            data->GetIGZUnknown()->QueryInterface(nTSWorld::cWallRemoveSpec::kIid, spec.AsPPVoid());
            segment = spec->mSegment;
            id = spec->mId;
        }
        // The tiles beside a room-dividing wall, on the level the wall's top opens onto.
        const nTSWorld::WorldPoint top{segment.from.x, segment.from.y, segment.from.level + 1};
        if (world->IsInWorldPoint(&top) && worldcatalog::DividesRoomKind1(&id)) {
            const float *const rect = &segment.from.x;
            worldmath::TileQuadrant sides[2];
            worldrect::SegmentToQuadrants(&sides[0], rect);
            worldrect::ReversedSegmentToQuadrants(&sides[1], rect);
            for (const worldmath::TileQuadrant &side : sides) {
                const WorldTile tile{side.x, side.y, side.level + 1, kWholeTile, {}};
                if (!world->IsInside(&tile)) continue;
                RefreshTile(&tile, nullptr);
                const TileCoord cell = CellOf(tile);
                QueueTileRebuild(&cell);
            }
        }
        break;
    }
    case kMsgFloorVisibility: {
        cRZAutoRefCount<nTSWorld::cFloorVisibilityChange> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cFloorVisibilityChange::kIid, change.AsPPVoid());
        const WorldTile tile = change->mTile;
        RefreshTile(&tile, nullptr);
        if (tile.level == 0 && !world->HasAnyFloor(&tile, tile.segments, true)) {
            if (world->GetFloorVisibility(&tile, nullptr)) {
                Tiles(mTerrain)->UpdateTileTriangles(&tile);
            } else {
                Tiles(mTerrain)->ClearTileTriangles(&tile);
            }
        }
        break;
    }
    case kMsgRoomChanged:
    case kMsgRoomAboveChanged: {
        const uint16_t id = static_cast<uint16_t>(data->GetData1());
        RefreshRoom(&id, type == kMsgRoomAboveChanged ? 1 : 0);
        break;
    }
    case kMsgFloorElevation: {
        cRZAutoRefCount<nTSWorld::cFloorElevationChange> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cFloorElevationChange::kIid, change.AsPPVoid());
        const cRZAutoRefCount<cIFloor> floor(GetFloor(change->mLevel));
        // ORIGINAL-BUG (0x30e470): GetFloor is not checked for null if change->mLevel is outside loaded levels.
        floor->SetCornerHeight(change->mX, change->mY, change->mHeight);
        if (change->mLevel > 0) {
            const TileCoord corner{change->mX, change->mY, change->mLevel};
            QueueCornerRebuild(&corner);
        }
        break;
    }
    case kMsgPoolAdded:
    case kMsgPoolRemoved: {
        auto *const pools = As<cIWorldCurvedPoolQueries>(world->GetCurvedPools());
        const CurvedPoolRecord *const pool = pools->GetPool(static_cast<int32_t>(data->GetData1()));
        if (!pool) break;
        // The ground tiles around the pool's: a patterned, visible quadrant is queued again.
        const TileCoord lo{pool->mTile[0] - 1, pool->mTile[1] - 1, 0};
        const TileCoord hi{pool->mTile[0] + 1, pool->mTile[1] + 1, 0};
        TileBoxIterator box;
        box.ConstructQuadrants(&lo, &hi);
        while (!box.Done()) {
            TileCoordQuadrant q;
            box.GetQuadrant(&q);
            const WorldTile tile = ToTile(q);
            if (world->GetFloorVisibility(&tile, nullptr)) {
                const WorldName name = world->GetFloorPatternName(&tile);
                if (!SameName(name.text, world->GetEmptyPatternName().text)) {
                    SetFloorPattern(&name.text, &tile, static_cast<uint16_t>(world->GetFloorRotation(&tile)));
                }
            }
            box.NextQuadrant();
        }
        break;
    }
    default:
        break;
    }
    return true;
}

// 0x3adf40 (noinline: tests/sg_floor_manager.cpp hot-patches this entry via shape::StandIn when testing DoMessage)
__declspec(noinline) void __cdecl SetReflectionFloorsEnabled(bool enabled)
{
    ConfigureReflectionFloors(enabled ? "1" : "0", 1.0f, 1.0f);
}

// 0x3adf80
void __cdecl ConfigureReflectionFloors(const char *useReflectionValue, float ratioW, float ratioH)
{
    nGZSceneGraph::cIMaterialParser *const parser = GetMaterialParserCached();
    cRZString ratioWText;
    cRZString ratioHText;
    ratioWText.Sprintf("%g", static_cast<double>(ratioW));
    ratioHText.Sprintf("%g", static_cast<double>(ratioH));
    parser->SetPair(nullptr, "ratioW", ratioWText.ToChar());
    parser->SetPair(nullptr, "ratioH", ratioHText.ToChar());
    parser->SetPair(nullptr, "useReflectionFloors", useReflectionValue);

    auto *const materials = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    nGZSceneGraph::MaterialRange range = materials->EntryRange();
    auto *const cursor = static_cast<nGZEvent::cIAttributeIDIterator *>(range.cursor);
    auto *const end = static_cast<nGZEvent::cIAttributeIDIterator *>(range.end);
    while (!cursor->IsEqual(end)) {
        const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(cursor->Get()));
        auto *const def = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material);
        if (def && def->GetMaterialType() && _stricmp(def->GetMaterialType(), "FloorReflective") == 0) {
            if (const char *const name = def->GetMaterialName()) materials->ReloadAll(name, 0);
        }
        cursor->Next();
    }
    if (range.end) range.end->Release();
    if (range.begin) range.begin->Release();
    if (range.cursor) range.cursor->Release();
}

} // namespace nTSSG
