// nTSSG::cAwningManager (lane 261207g): see the header.
#include "sg/cAwningManager.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSWeatherInfo.h"
#include "misc/Quaternion.h"
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "sg/AwningTileQueries.h"
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h" // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cLightingManager.h" // SkySampleKey
#include "sg/cRoofManager.h"     // SetTreeFlag10 (0x313690)
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/SimGeometry.h" // TileCentre
#include "ui/cTSMainToolbar.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <new>

namespace nTSSG {

static_assert(sizeof(cAwningManager) == cAwningManager::kSize, "awning manager size");
static_assert(sizeof(cAwningManager::Level) == 0x14, "awning level size");
static_assert(offsetof(cAwningManager, mLevels) == 0x08, "mLevels");
static_assert(offsetof(cAwningManager, mTiles) == 0x1c, "mTiles");
static_assert(offsetof(cAwningManager, mLoaded) == 0x28, "mLoaded");
static_assert(offsetof(cAwningManager, mMessageIds) == 0x2c, "mMessageIds");
static_assert(offsetof(cAwningManager, mMinLevel) == 0x34, "mMinLevel");
static_assert(offsetof(cAwningManager, mRefCount) == 0x3c, "mRefCount");
static_assert(offsetof(cAwningManager, mExtensions) == 0x40, "mExtensions");
static_assert(offsetof(cAwningManager, mWeatherLit) == 0x48, "mWeatherLit");

namespace {
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kBoundNodeClass = 0x5d3a239c;
constexpr uint32_t kBoundShapeIid = 0xfcfe5320; // nGZCompGeom::cIShape as the model's bounds answer it
// The shape ref\'s display-list flag kCull (cDisplayListSubsets.cpp): subsets outside the frustum are skipped.
constexpr uint16_t kCullSubsetsFlag = 0x80;
// Marks awnings: the ray query strategy with mask 1 << 0x1c (cQueryStrategyManager.cpp) picks them by it.
constexpr uint32_t kAwningNodeFlag = 0x1c;
constexpr const char *kPropsGroup = "Props";
constexpr const char *kShadowMapGroup = "ShadowMap";
constexpr const char *kWeatherLightGroup = "WeatherLight";

ifaces::cIPartitionManager *Rooms(nTSWorld::cIWorldDB *world)
{
    return As<ifaces::cIPartitionManager>(world->GetPartitions());
}

constexpr uint32_t kNoAwning = 0xffffffff; // GetAwning on a tile without one

// The tiles of one level that have an awning.
AwningCells AwningTilesOf(nTSWorld::cIWorldDB *world, int32_t level)
{
    worlditer::TileBoxIterator it;
    it.ConstructLevel(level, nullptr);
    AwningCells tiles;
    while (!it.Done()) {
        AwningCell tile;
        it.Get(&tile);
        if (world->GetAwning(reinterpret_cast<const nTSWorld::WorldTile *>(&tile)) != kNoAwning) {
            tiles.push_back(tile);
        }
        it.Next();
    }
    return tiles;
}
} // namespace

cAwningManager::cAwningManager()
{
    mMessageIds.insert(kViewChangedMessage);
    mMessageIds.insert(kWeatherMessageA);
    mMessageIds.insert(kWeatherMessageB);
    mMessageIds.insert(kWeatherMessageC);
    mMessageIds.insert(kWeatherMessageD);
}

cAwningManager::~cAwningManager() noexcept = default;

cAwningManager *__cdecl cAwningManager::Create() { return new cAwningManager; }

cAwningManager *__fastcall cAwningManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cAwningManager;
}

bool cAwningManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kUnknownIid || iid == cIAwningManager::kIid) {
        *out = static_cast<cIAwningManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cAwningManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cAwningManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialised = true;
    return true;
}

bool cAwningManager::Shutdown()
{
    if (mInitialised) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mInitialised = false;
    }
    return true;
}

void cAwningManager::Clear()
{
    DropLevels();
    mExtensions.clear();
    mMinLevel = 0;
    mLoaded = false;
}

void cAwningManager::DropLevels()
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    auto *const scene = system->GetSceneManager();
    const int32_t last = scene->LastFrame();
    const int32_t first = scene->FirstFrame();
    const int32_t count = static_cast<int32_t>(mLevels.size());
    for (int32_t i = 0; i < count; ++i) {
        if (first + i <= last) scene->RemoveNodeFromFrame(mLevels[i].mShapeRef.Get(), first + i);
    }
    mLevels.clear();
}

void cAwningManager::Update()
{
    if (!mLoaded) return;
    const uint32_t count = static_cast<uint32_t>(mLevels.size());
    for (uint32_t i = 0; i < count; ++i) {
        if (!mLevels[i].mDirty) continue;
        mLevels[i].mGeometry->Rebuild();
        BindLevelMaterials(i);
        mLevels[i].mDirty = false;
    }
}

void cAwningManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t oldEnd = oldMin + static_cast<int32_t>(mLevels.size());
    if (oldMin == minLevel && oldEnd - 1 == maxLevel) return;
    mMinLevel = minLevel;
    GetCachedSceneManager(); // the answer is not used
    if (oldEnd > oldMin && maxLevel >= oldMin && minLevel <= oldEnd - 1) {
        // ORIGINAL-BUG: levels the range loses are popped without taking their shape refs out of the scene's frames
        // (only DropLevels does that, called just on the other path); the frames keep the nodes.
        const int32_t below = minLevel - oldMin;
        if (below < 0) {
            for (int32_t i = 0; i < -below; ++i) mLevels.emplace_front();
            for (int32_t i = 1; i <= -below; ++i) CreateLevel(oldMin - i);
        } else {
            for (int32_t i = 0; i < below; ++i) mLevels.pop_front();
        }
        const int32_t above = maxLevel - (oldEnd - 1);
        if (above > 0) {
            for (int32_t i = 0; i < above; ++i) mLevels.emplace_back();
            for (int32_t i = 0; i < above; ++i) CreateLevel(oldEnd + i);
        } else {
            for (int32_t i = 0; i < -above; ++i) mLevels.pop_back();
        }
    } else {
        DropLevels();
        const int32_t count = maxLevel - minLevel + 1;
        mLevels.resize(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) CreateLevel(minLevel + i);
    }
}

void cAwningManager::Load()
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    mLevels.resize(static_cast<size_t>(world->GetLevelCount()));
    mMinLevel = world->GetMinLevel();
    for (int32_t level = mMinLevel; level <= world->GetMaxLevel(); ++level) CreateLevel(level);
}

cAwningManager::Level *cAwningManager::LevelAt(int32_t level)
{
    return &mLevels[static_cast<size_t>(level - worldsvc::CachedWorldDB()->GetMinLevel())];
}

void cAwningManager::CreateLevel(int32_t level)
{
    Level &entry = *LevelAt(level);
    entry.mShapeRef = nullptr;
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, entry.mShapeRef.AsPPVoid());
    entry.mShape = nullptr;
    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, entry.mShape.AsPPVoid());
    entry.mShapeRef->AddShape(entry.mShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(entry.mShapeRef.Get(), level);
    }
    entry.mShapeRef->SetShapeFlags(kCullSubsetsFlag);
    entry.mAwnings = nullptr;
    GZCOM()->GetClassObject(cAwningGeometryNode::kTypeId, cIAwningGeometryNode::kIid, entry.mAwnings.AsPPVoid());
    entry.mGeometry = nullptr;
    entry.mAwnings->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, entry.mGeometry.AsPPVoid());
    entry.mShape->AddPart(entry.mGeometry.Get(), 0);
}

void cAwningManager::UpdateLevel(uint32_t level, const AwningCells *tiles)
{
    // ORIGINAL-BUG: the original tests `level > size`, letting the index one past the last level through to an
    // out-of-range deque access. Fixed here: that index returns too.
    if (level >= mLevels.size()) return;
    mTiles = *tiles;
    mLevels[level].mDirty = true;
    mLevels[level].mAwnings->UpdateTiles(tiles);
    for (const AwningCell &tile : *tiles) PlaceTile(&tile);
}

void cAwningManager::RebuildAll()
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t maxLevel = world->GetMaxLevel();
    // ORIGINAL-BUG: levels 0..max are walked and index mLevels directly, while mLevels starts at mMinLevel (as
    // CreateLevel indexes it): with a minimum level below zero the two disagree.
    for (int32_t level = 0; level <= maxLevel; ++level) CreateLevel(level);
    for (int32_t i = 0; i <= maxLevel; ++i) {
        const AwningCells tiles = AwningTilesOf(world, i);
        mLevels[i].mAwnings->UpdateTiles(&tiles);
        for (const AwningCell &tile : tiles) PlaceTile(&tile);
        mTiles = tiles;
        mLevels[i].mGeometry->Rebuild();
        BindLevelMaterials(i);
    }
    mLoaded = true;
    for (const Level &level : mLevels) {
        nGZSceneGraph::ResetShapesInTree(
            static_cast<nGZSceneGraph::cICompositionTreeNode *>(level.mShapeRef.Get()));
    }
}

void cAwningManager::BindLevelMaterials(uint32_t index)
{
    if (index >= mLevels.size()) return;
    ifaces::cIPartitionManager *const rooms = Rooms(worldsvc::CachedWorldDB());
    AwningSubsetNames names;
    if (mLevels[index].mAwnings->ListSubsetNames(&mTiles, &names)) {
        for (const AwningSubsetName &entry : names) {
            const char *const subset = entry.mName.c_str();
            float centre[3];
            simgeom::TileCentre(centre, reinterpret_cast<const int32_t *>(&entry.mTile));
            const uint16_t room = static_cast<uint16_t>(rooms->GetRoomAtPosition(centre, 0, 0));
            const int32_t light = SkySampleKey(room);
            nGZSceneGraph::cIShape *const shape = mLevels[index].mShape.Get();
            shape->BindMaterial(entry.mMaterial.c_str(), subset);
            shape->AddRenderGroup(kPropsGroup, subset);
            shape->AddRenderGroup(kShadowMapGroup, subset);
            shape->SetRenderGroupMask(1, subset);
            shape->SetSubsetWord(light, subset);
        }
    }
    mTiles.clear();
}

void cAwningManager::PlaceTile(const AwningCell *tile)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    AwningTileSource source{};
    source.mId = static_cast<int32_t>(world->GetAwning(reinterpret_cast<const nTSWorld::WorldTile *>(tile)));
    if (static_cast<uint32_t>(source.mId) == kNoAwning) {
        RemoveTile(tile);
        return;
    }
    cRZAutoRefCount<nGZSceneGraph::cIExplicitBoundNode> node;
    GZCOM()->GetClassObject(kBoundNodeClass, nGZSceneGraph::cIExplicitBoundNode::kIid, node.AsPPVoid());
    node->SetFlag(kAwningNodeFlag, true);
    static_assert(offsetof(AwningCell, x) == offsetof(nTSWorld::WorldTile, x) &&
                      offsetof(AwningCell, y) == offsetof(nTSWorld::WorldTile, y) &&
                      offsetof(AwningCell, level) == offsetof(nTSWorld::WorldTile, level),
                  "AwningCell matches WorldTile (x, y, level) prefix");
    const uint32_t index =
        worldlot::GetOrComputeAwningIndex(reinterpret_cast<const nTSWorld::WorldTile *>(tile), world);
    // ORIGINAL-BUG: for an index of 40 or more neither the kind (the source's second word) nor the turns are written,
    // and the original reads them anyway. Here the kind is then -1 and the turns zero.
    source.mValue = -1;
    int32_t turns = 0;
    worldlot::AwningKindAndTurns(index, &source.mValue, &turns);
    const int32_t level = tile->level - world->GetMinLevel();
    cRZAutoRefCount<cIGZUnknown> model;
    mLevels[level].mAwnings->FindModel(&source, &source.mValue, reinterpret_cast<cIGZUnknown **>(model.AsPPVoid()));
    if (!model) return;

    uint32_t info[8];
    static_cast<nGZSceneGraph::cIShape *>(model.Get())->GetRenderInfo(info);
    if (info[3] != 0) return;
    auto *const bounds = reinterpret_cast<cIGZUnknown **>(info[7]);
    cRZAutoRefCount<nGZCompGeom::cIShape> box;
    if (bounds && *bounds) (*bounds)->QueryInterface(kBoundShapeIid, box.AsPPVoid());
    if (!box) return;
    node->SetShape(box.Get());

    float position[3];
    worldmath::TileCentreOnGround(position, reinterpret_cast<const int32_t *>(tile));
    const float axis[3] = {0.0f, 0.0f, 1.0f};
    const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(
        axis, static_cast<double>(static_cast<float>(turns / 2) * kHalfPi * 0.5f));
    node->SetTranslation(position);
    node->SetRotation(reinterpret_cast<const float *>(&rotation));

    auto *const made = new cAwningDataExtension;
    const cRZAutoRefCount<cIAwningDataExtension> extension(made);
    node->AddExtension(extension->AsExtension());
    extension->SetData(*tile, node.Get());
    static_cast<cISceneManager *>(GetCachedSceneManager())->AddChildNode(mLevels[level].mShapeRef.Get(), node.Get());
    mExtensions[*tile] = extension;
}

void cAwningManager::RemoveTile(const AwningCell *tile)
{
    const auto it = mExtensions.find(*tile);
    if (it == mExtensions.end()) return;
    const cRZAutoRefCount<cIAwningDataExtension> extension = it->second;
    AwningCell stored{-1, -1, 0};
    nGZSceneGraph::cIObjectGraphNode *const node = extension->GetData(&stored);
    if (!node) return;
    const int32_t level = tile->level - worldsvc::CachedWorldDB()->GetMinLevel();
    static_cast<nGZSceneGraph::cICompositionTreeNode *>(mLevels[level].mShapeRef.Get())
        ->RemoveChild(static_cast<nGZSceneGraph::cICompositionTreeNode *>(node));
    mExtensions.erase(it);
}

void cAwningManager::SetLevelHidden(int32_t level, bool hidden)
{
    if (!mLoaded) return;
    Level *const entry = LevelAt(level);
    if (entry->mShapeRef) SetTreeFlag10(static_cast<cIGZUnknown *>(entry->mShapeRef.Get()), hidden);
}

bool cAwningManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    const uint32_t type = data->GetType();
    if (type == kWeatherMessageA || type == kWeatherMessageB || type == kWeatherMessageC ||
        type == kWeatherMessageD) {
        UpdateWeatherLight();
    } else if (type == kViewChangedMessage && mLoaded) {
        const int32_t wallMode = static_cast<int32_t>(data->GetData3());
        const int32_t level = static_cast<int32_t>(data->GetData1());
        const int32_t viewed = static_cast<int32_t>(data->GetData4());
        SetLevelHidden(level, level < viewed || wallMode == 2 || wallMode == 3);
    }
    return false;
}

void cAwningManager::UpdateWeatherLight()
{
    const cRZAutoRefCount<cIGZUnknown> weather(static_cast<cIGZUnknown *>(TSGlobals()->GetWeatherInfo()));
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    ifaces::cIPartitionManager *const rooms = Rooms(world);
    const int32_t mode = static_cast<cITSMainToolbar *>(GetCachedSingletonB())->PanelMode();
    uint32_t snow = 0;
    if (mode != 3 && mode != 4 && weather) {
        auto *const info = As<ifaces::cITSWeatherInfo>(weather.Get());
        if (info->GetPrecipitationKind() == 1) snow = info->GetPrecipitationIntensity();
    }
    if ((snow != 0) == mWeatherLit) return;
    mWeatherLit = snow != 0;
    const int32_t maxLevel = world->GetMaxLevel();
    if (mLevels.empty() || static_cast<uint32_t>(maxLevel) >= mLevels.size() || maxLevel < 0) return;
    // ORIGINAL-BUG: as in RebuildAll, levels 0..max index mLevels directly although it starts at mMinLevel.
    for (int32_t level = 0; level <= maxLevel; ++level) {
        const AwningCells tiles = AwningTilesOf(world, level);
        AwningSubsetNames names;
        if (!mLevels[level].mAwnings || !mLevels[level].mAwnings->ListSubsetNames(&tiles, &names)) continue;
        for (const AwningSubsetName &entry : names) {
            const char *const subset = entry.mName.c_str();
            if (!mWeatherLit) {
                mLevels[level].mShape->RemoveRenderGroup(kWeatherLightGroup, subset);
                continue;
            }
            float centre[3];
            simgeom::TileCentre(centre, reinterpret_cast<const int32_t *>(&entry.mTile));
            if (static_cast<uint16_t>(rooms->GetRoomAtPosition(centre, 0, 0)) == 0) {
                mLevels[level].mShape->AddRenderGroup(kWeatherLightGroup, subset);
            }
        }
    }
}

} // namespace nTSSG
