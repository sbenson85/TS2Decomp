// nTSSG::cWallManager (lane 261212o, world-lot WL-W2c1): see the header.
#include "sg/cWallManager.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesE.h"     // GetCachedQueriedObject: the material manager
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB: the main toolbar
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"     // GrowByShapeBounds
#include "sg/SgSystemService.h" // GetCachedSceneManager, GetCachedStateService
#include "sg/cGeometryNode.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightingManager.h" // SegmentLess
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h" // ShapeMaterialHandle
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWallCutawayManager.h"
#include "sg/cWallGeometryNode.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/RoofMath.h" // UlpsClose
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h" // SegmentOnDeckFoundation
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h" // TileObject
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include <tuple>

namespace nTSSG {

static_assert(sizeof(cWallManager) == cWallManager::kSize, "cWallManager size");
static_assert(offsetof(cWallManager, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cWallManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cWallManager, mCutaway) == 0x14, "mCutaway");
static_assert(offsetof(cWallManager, mLoaded) == 0x18, "mLoaded");
static_assert(offsetof(cWallManager, mSystem) == 0x1c, "mSystem");
static_assert(offsetof(cWallManager, mMinLevel) == 0x20, "mMinLevel");
static_assert(offsetof(cWallManager, mLevels) == 0x24, "mLevels");
static_assert(offsetof(cWallManager, mGraphs) == 0x38, "mGraphs");
static_assert(offsetof(cWallManager, mRooms) == 0x50, "mRooms");
static_assert(offsetof(cWallManager, mPatternChanges) == 0x58, "mPatternChanges");
static_assert(offsetof(cWallManager, mCutouts) == 0x60, "mCutouts");
static_assert(offsetof(cWallManager, mTagSubsetsByRoom) == 0x68, "mTagSubsetsByRoom");

static_assert(sizeof(LevelWalls) == 0x16c, "LevelWalls size");
static_assert(offsetof(LevelWalls, mKinds) == 0x04, "LevelWalls::mKinds");
static_assert(sizeof(WallKindSet) == 0x3c, "WallKindSet size");
static_assert(offsetof(WallKindSet, mGeometry) == 0x04, "WallKindSet::mGeometry");
static_assert(offsetof(WallKindSet, mWallGeometry) == 0x08, "WallKindSet::mWallGeometry");
static_assert(offsetof(WallKindSet, mShape) == 0x0c, "WallKindSet::mShape");
static_assert(offsetof(WallKindSet, mSegments) == 0x10, "WallKindSet::mSegments");
static_assert(offsetof(WallKindSet, mPieces) == 0x20, "WallKindSet::mPieces");
static_assert(offsetof(WallKindSet, mPieceSet) == 0x30, "WallKindSet::mPieceSet");
static_assert(offsetof(WallKindSet, mNeedRebuildA) == 0x38, "WallKindSet::mNeedRebuildA");
static_assert(offsetof(WallKindSet, mNeedRebuild) == 0x39, "WallKindSet::mNeedRebuild");
static_assert(offsetof(WallKindSet, mSegmentsChanged) == 0x3a, "WallKindSet::mSegmentsChanged");
static_assert(sizeof(WallPiece) == 0x7c, "WallPiece size");
static_assert(offsetof(WallPiece, mName) == 0x5c, "WallPiece::mName");
static_assert(offsetof(WallKindSet, mVertexMaterialAdded) == 0x3b, "WallKindSet::mVertexMaterialAdded");
static_assert(offsetof(WallPiece, mMaterial) == 0x04, "WallPiece::mMaterial");
static_assert(offsetof(WallPiece, mMask) == 0x24, "WallPiece::mMask");
static_assert(offsetof(WallPiece, mRoom) == 0x44, "WallPiece::mRoom");
static_assert(offsetof(WallPiece, mTileX) == 0x48, "WallPiece::mTileX");
static_assert(offsetof(WallPiece, mHighlight) == 0x50, "WallPiece::mHighlight");
static_assert(offsetof(WallPiece, mPage) == 0x54, "WallPiece::mPage");
static_assert(offsetof(WallPiece, mPool) == 0x58, "WallPiece::mPool");
static_assert(sizeof(WallPatternChange) == 0x20, "WallPatternChange size");
static_assert(offsetof(WallPatternChange, mFence) == 0x18, "WallPatternChange::mFence");
static_assert(offsetof(WallPatternChange, mPattern) == 0x1c, "WallPatternChange::mPattern");

namespace {

using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallGraph;
using nTSWorld::cIWallVertex;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldTile;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;

// The messages the manager listens to (the constructor's order).
constexpr uint32_t kMsgRoomChanged = 0x2b4d18fb;      // data 1: the room
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;        // nTSWorld::cWallAddSpec
constexpr uint32_t kMsgWallRemoved = 0xeb4d16d5;      // nTSWorld::cWallRemoveSpec
constexpr uint32_t kMsgPatternChanged = 0x2b4cf31e;   // nTSWorld::cWallPatternChange
constexpr uint32_t kMsgFloorElevation = 0xab4cf0b5;   // nTSWorld::cFloorElevationChange
constexpr uint32_t kMsgLevelRaised = 0xcb46c21d;      // data 1: the level, data 2: lowered (non-zero raised)

// The wall graphs the six kinds draw (cIPartitionManager::GraphForKind).
constexpr int32_t kGraphForKind[cWallManager::kKindCount] = {0, 1, 2, 8, 10, 11};
constexpr int32_t kRaisedWallGraph = 3; // the raised walls Load clears
constexpr int32_t kPostGraph = 7;       // every wall and fence end
constexpr uint32_t kRaisedWallId = 0x1d;
constexpr uint32_t kFenceWallId = 0x12d;

// Kind indices (mKinds, mGraphs).
constexpr int32_t kKindWall = 0;
constexpr int32_t kKindUnraised = 1;
constexpr int32_t kKindRole2 = 2;
constexpr int32_t kKindHalf = 3;
constexpr int32_t kKindFence = 4;
constexpr int32_t kKindHalfHigh = 5;
// The kinds a wall's pattern, highlight or piece parameters can be on, in the order the slots search them.
constexpr int32_t kPatternKinds[] = {kKindWall, kKindRole2, kKindHalf, kKindHalfHigh, kKindFence};
constexpr int32_t kHighlightKinds[] = {kKindWall, kKindRole2, kKindHalf, kKindFence, kKindHalfHigh};
constexpr int32_t kParamKinds[] = {kKindWall, kKindRole2, kKindHalf, kKindFence, kKindHalfHigh};

constexpr int32_t kViewWallsDown = 1;  // the toolbar's view with walls cut down: half walls are not raised
constexpr int32_t kViewWallsUp = 0;    // the toolbar's view with walls up: snow re-pieces the walls
constexpr int32_t kPanelBuild = 4;     // the toolbar's build panel: cut-away walls leave kind 8/9 objects alone
constexpr float kFenceParamScale = 0.6666667f;
constexpr float kHalfHighParamOffset = 0.75f;
constexpr float kRunClearance = 0.0375f;

// The object model interface UpdateObjectsOnWall and IsWallRunClear ask objects for (nTSSG::cIObject).
constexpr uint32_t kObjectModelClass = 0xfa1c39f7;
constexpr uint32_t kObjectModelIid = 0xfa1c39ed;
constexpr uint32_t kObjectNodeOptionCutaway = 1;

constexpr uint32_t kMaterialDefinitionClass = cMaterialDefinition::kClassId;
constexpr uint32_t kMaterialSourceWall = 2; // cIMaterialManager::AddMaterial's source
constexpr uint32_t kNoMaterial = 0xffffffff;
constexpr uint32_t kDefaultWallKey = 1;     // the catalogue wall whose pattern stands in for a missing one
constexpr uint32_t kPatternTypeWall = 0;

constexpr const char *kTrueText = "true";
constexpr const char *kFalseText = "false";

cIWorldDB *World() { return worldsvc::CachedWorldDB(); }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// A wall-graph position (three words: x, y and the level's raw bits) as a vertex.
LayerVertex VertexAt(const float *position)
{
    LayerVertex v;
    v.x = position[0];
    v.y = position[1];
    std::memcpy(&v.level, position + 2, sizeof(v.level));
    return v;
}

WallSegment Reversed(const WallSegment &segment) { return WallSegment{segment.to, segment.from}; }

// The tile the quadrant record names (its segments byte unset).
WorldTile TileOf(const worldmath::TileQuadrant &q)
{
    WorldTile tile{};
    tile.x = q.x;
    tile.y = q.y;
    tile.level = q.level;
    return tile;
}

bool SameEnd(const LayerVertex &a, const LayerVertex &b)
{
    return a.level == b.level && nTSWorld::roof::UlpsClose(a.x, b.x) && nTSWorld::roof::UlpsClose(a.y, b.y);
}

// The tile IsWallRunClear collects (x, y, level), in its set's order.
struct RunTile {
    int32_t x, y, level;
    bool operator<(const RunTile &o) const { return std::tie(x, y, level) < std::tie(o.x, o.y, o.level); }
};

// The wall product the catalogue files under a key: its slot 2 names the pattern new walls default to.
cIWallPatternDefault *DefaultWall(cITSCatalog *catalog)
{
    return static_cast<cIWallPatternDefault *>(catalog->FindWallByKey(kDefaultWallKey));
}

const char *PatternMaterial(cITSCatalog *catalog, const char *pattern)
{
    // ORIGINAL-BUG: 0x303a20: an unknown pattern is dereferenced unchecked, as in the original.
    return static_cast<cIPatternProduct *>(catalog->FindPattern(kPatternTypeWall, pattern, true))->MaterialName();
}

// The model node an object answers for kObjectModelIid, held for one use. cIObject reaches cIGZUnknown twice (its node
// face and its virtual cIEdithObjectAggregate base); the game releases it through the virtual base (0x300ce0, 0x2ff520).
class ObjectNodeRef {
public:
    ObjectNodeRef() = default;
    ObjectNodeRef(const ObjectNodeRef &) = delete;
    ObjectNodeRef &operator=(const ObjectNodeRef &) = delete;
    ~ObjectNodeRef()
    {
        if (mNode != nullptr) {
            static_cast<cIEdithObjectAggregate *>(Get())->Release();
        }
    }
    void *Out() { return &mNode; }
    cIObject *Get() const { return static_cast<cIObject *>(mNode); }
    cIObject *operator->() const { return Get(); }

private:
    void *mNode = nullptr;
};

} // namespace

// 0x2feb70: the same segment (levels equal, coordinates within 32 ulps) orders by the fence byte, otherwise by
// the lighting manager's segment order.
bool WallPatternChangeLess::operator()(const WallPatternChange &a, const WallPatternChange &b) const
{
    if (SameEnd(a.mSegment.from, b.mSegment.from) && SameEnd(a.mSegment.to, b.mSegment.to)) {
        return a.mFence < b.mFence;
    }
    return cLightingManager::SegmentLess(&a.mSegment.from.x, &b.mSegment.from.x);
}

// ---- lifecycle ----

cWallManager *__cdecl cWallManager::Create() { return new cWallManager(); }

cWallManager *__fastcall cWallManagerAdapters::Construct(void *memory, void *) { return new (memory) cWallManager(); }

cWallManager::cWallManager()
{
    mMessageIds.insert(kMsgRoomChanged);
    mMessageIds.insert(kMsgWallAdded);
    mMessageIds.insert(kMsgWallRemoved);
    mMessageIds.insert(kMsgPatternChanged);
    mMessageIds.insert(kMsgFloorElevation);
    mMessageIds.insert(kMsgLevelRaised);
}

cWallManager::~cWallManager() noexcept = default;

bool cWallManager::QueryInterface(uint32_t iid, void **out)
{
    if (out != nullptr && (iid == kUnknownIid || iid == cIWallManager::kIid)) {
        *out = static_cast<cIWallManager *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cWallManager::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) {
        delete this;
        return 0;
    }
    return count;
}

bool cWallManager::Init()
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mSystem = static_cast<cITSSGSystem *>(GetCachedStateService());
    mCutaway = new cWallCutawayManager();
    mCutaway->SetWallManager(this);
    mCutaway->Init();
    return true;
}

bool cWallManager::Shutdown()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mSystem = nullptr;
    if (mCutaway) {
        mCutaway->Shutdown();
        mCutaway = nullptr;
    }
    return true;
}

void cWallManager::Load()
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    for (int32_t k = 0; k < kKindCount; ++k) {
        mGraphs[k] = partitions->GraphForKind(kGraphForKind[k]);
    }

    // Raised walls left in the world are rebuilt from the level state, never loaded.
    {
        cRZAutoRefCount<cIWallGraph> raised(partitions->GraphForKind(kRaisedWallGraph));
        for (uint32_t i = 0; i < partitions->SegmentCount(); ++i) {
            const WallSegment segment = partitions->GetSegment(i);
            if (partitions->GetWallId(&segment) == kRaisedWallId && raised->FindWall(&segment.from.x)) {
                raised->RemoveWall(&segment.from.x);
            }
        }
        partitions->RemoveRaisedWalls();
    }

    cIWorldDB *const world = World();
    const int32_t maxLevel = world->GetMaxLevel();
    const int32_t count = world->GetLevelCount();
    mMinLevel = world->GetMinLevel();
    mLevels.resize(count);
    for (LevelWalls &level : mLevels) {
        level.mRaisedState = 0;
    }
    for (int32_t level = mMinLevel; level <= maxLevel; ++level) {
        BuildLevel(level);
    }

    const uint32_t fences = partitions->FenceCount();
    const uint32_t walls = partitions->SegmentCount() - fences;
    for (uint32_t i = 0; i < walls; ++i) {
        const WallSegment segment = partitions->GetSegment(i);
        uint32_t wallId = partitions->GetWallId(&segment);
        if (worldcatalog::IsKind0Or3(&wallId) && worldcatalog::UsesRoleGraphs(&wallId)) {
            const nTSWorld::WorldName front = partitions->GetWallRecord(&segment);
            const WallSegment reversed = Reversed(segment);
            const nTSWorld::WorldName back = partitions->GetWallRecord(&reversed);
            AddWallGeometry(&segment, &wallId, &front.text, &back.text, false);
        }
    }
    for (uint32_t i = 0; i < fences; ++i) {
        const WallSegment fence = partitions->GetFence(i);
        uint32_t wallId = kFenceWallId;
        const nTSWorld::WorldName front = partitions->GetFenceRecord(&fence);
        const WallSegment reversed = Reversed(fence);
        const nTSWorld::WorldName back = partitions->GetFenceRecord(&reversed);
        AddWallGeometry(&fence, &wallId, &front.text, &back.text, false);
    }

    Flush();
    mLoaded = true;
}

void cWallManager::Clear()
{
    Flush();
    RemoveLevelsFromScene();
    if (mCutaway) {
        mCutaway->Clear();
    }
    mLoaded = false;
}

void cWallManager::Update()
{
    if (!mLoaded) {
        return;
    }
    ApplyCutouts();
    ApplyPatternChanges();
    if (mCutaway) {
        mCutaway->Update(nullptr);
    }
    Flush();
}

void cWallManager::UpdateWithCamera(nGZSceneGraph::cIViewerRefNode *camera)
{
    if (!mLoaded) {
        return;
    }
    ApplyPatternChanges();
    if (mCutaway) {
        mCutaway->Update(camera);
    }
    Flush();
}

// ---- walls ----

void cWallManager::AddWall(const WallSegment *segment, const uint32_t *wallId, const char *const *front,
                           const char *const *back)
{
    AddWallGeometry(segment, wallId, front, back, true);
}

bool cWallManager::RemoveWall(const WallSegment *segment, bool fence)
{
    cIPartitionManager *const partitions = World()->GetPartitions(); // fetched for fences too
    uint32_t wallId = fence ? kFenceWallId : partitions->GetWallId(segment);
    if (!worldcatalog::IsKind0Or3(&wallId) && !worldcatalog::IsFenceId(&wallId)) {
        return false;
    }
    int32_t kind = kKindUnraised;
    if (worldcatalog::HasGraphRole2(&wallId)) {
        kind = kKindRole2;
    } else if (worldcatalog::HasGraphRole1(&wallId)) {
        kind = kKindWall;
    } else if (worldcatalog::IsKind3(&wallId)) {
        kind = mGraphs[kKindHalfHigh]->FindWall(&segment->from.x) ? kKindHalfHigh : kKindHalf;
    } else if (worldcatalog::IsFenceId(&wallId)) {
        kind = kKindFence;
    }
    RemoveWallGeometry(segment, kind);
    return true;
}

void cWallManager::RemoveWallGeometry(const WallSegment *segment, int32_t kind)
{
    RemoveSegmentPieces(segment, kind);
    RemoveSegmentRecords(segment, kind);
    RemoveSegmentLighting(segment, kind, 0);
}

bool cWallManager::SetWallPattern(const char *const *pattern, const WallSegment *segment, bool fence)
{
    bool found = false;
    for (int32_t kind : kPatternKinds) {
        if ((!fence || kind == kKindFence) && mGraphs[kind]->FindWall(&segment->from.x)) {
            found = true;
            break;
        }
    }
    if (!found) {
        return false;
    }
    const WallPatternChange change{*segment, fence, *pattern};
    const auto range = mPatternChanges.equal_range(change);
    mPatternChanges.erase(range.first, range.second);
    mPatternChanges.insert(change);
    return true;
}

bool cWallManager::ApplyWallPattern(const char *const *pattern, const WallSegment *segment, bool fence)
{
    for (int32_t kind : kPatternKinds) {
        if ((!fence || kind == kKindFence) && mGraphs[kind]->FindWall(&segment->from.x)) {
            UpdateWallSide(segment, kind, 0, PatternMaterialName(pattern), nullptr, nullptr, nullptr);
            return true;
        }
    }
    return false;
}

bool cWallManager::HighlightWall(const WallSegment *segment, bool highlight)
{
    for (int32_t kind : kHighlightKinds) {
        if (mGraphs[kind]->FindWall(&segment->from.x)) {
            UpdateWallSide(segment, kind, 0, nullptr, nullptr, nullptr, &highlight);
            return true;
        }
    }
    return false;
}

const char *cWallManager::PatternMaterialName(const char *const *pattern)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    auto *const product = static_cast<cIPatternProduct *>(catalog->FindPattern(kPatternTypeWall, *pattern, true));
    if (product == nullptr) {
        return nullptr;
    }
    const char *const material = product->MaterialName();
    if (material != nullptr && material[0] != '\0' && GetCachedQueriedObject()->IsAvailable(material)) {
        return material;
    }
    // ORIGINAL-BUG: 0x303a20: the default wall is used unchecked, as in the original.
    return PatternMaterial(catalog, DefaultWall(catalog)->DefaultPatternName());
}

void cWallManager::SetSegmentCutout(const WallSegment *segment, const char *name, bool deferred)
{
    if (!deferred) {
        ApplyCutout(segment, name);
    } else {
        mCutouts[*segment] = name;
    }
}

// ---- levels ----

WallKindSet &cWallManager::KindAt(int32_t level, int32_t kind)
{
    // ORIGINAL-BUG: 0x3039a0: the level is not range-checked against the built levels, as in the original.
    return mLevels[level - World()->GetMinLevel()].mKinds[kind];
}

void cWallManager::SetLevelRange(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t count = static_cast<int32_t>(mLevels.size());
    const int32_t oldMax = oldMin + count - 1;
    if (oldMax == maxLevel && oldMin == minLevel) {
        return;
    }
    mMinLevel = minLevel;
    const int32_t topDelta = maxLevel - oldMax;
    const int32_t bottomDelta = minLevel - oldMin;
    GetCachedSceneManager(); // the original fetches the scene manager here and never uses it

    if (count > 0 && oldMin <= maxLevel && minLevel <= oldMax) {
        if (bottomDelta < 0) {
            for (int32_t i = 0; i < -bottomDelta; ++i) {
                mLevels.emplace_front();
            }
            for (int32_t i = 0; i < -bottomDelta; ++i) {
                BuildLevel(oldMin - 1 - i);
            }
        } else {
            // Levels dropped from the bottom keep their nodes in the scene frames.
            for (int32_t i = 0; i < bottomDelta; ++i) {
                mLevels.pop_front();
            }
        }
        if (topDelta > 0) {
            for (int32_t i = 0; i < topDelta; ++i) {
                mLevels.emplace_back();
            }
            for (int32_t i = 0; i < topDelta; ++i) {
                BuildLevel(oldMax + 1 + i);
            }
            return;
        }
        for (int32_t i = 0; i < -topDelta; ++i) {
            mLevels.pop_back();
        }
        return;
    }

    mLevels.clear();
    const int32_t newCount = maxLevel - minLevel + 1;
    mLevels.resize(newCount);
    for (int32_t i = 0; i < newCount; ++i) {
        BuildLevel(minLevel + i);
    }
}

void cWallManager::SetLevelRaised(int32_t level, bool raised)
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    const int32_t index = level - World()->GetMinLevel();
    if (index < 0 || index >= static_cast<int32_t>(mLevels.size())) {
        return;
    }
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        if (kind == kKindUnraised || kind == kKindFence) {
            continue;
        }
        WallKindSet &set = KindAt(level, kind);
        // ORIGINAL-BUG: 0x302b50: a kind without wall geometry is dereferenced unchecked, as in the original.
        set.mWallGeometry->UpdateAllHeights(!raised);
        set.mNeedRebuild = true;
    }
    const uint32_t walls = partitions->SegmentCount() - partitions->FenceCount();
    for (uint32_t i = 0; i < walls; ++i) {
        const WallSegment segment = partitions->GetSegment(i);
        if (segment.from.level != level) {
            continue;
        }
        uint32_t wallId = partitions->GetWallId(&segment);
        if (worldcatalog::UnidentifiedQueryC(&wallId) && worldcatalog::UnidentifiedQueryB(&wallId)) {
            cWallManager::UpdateObjectsOnWall(&segment, raised);
            const WallSegment reversed = Reversed(segment);
            cWallManager::UpdateObjectsOnWall(&reversed, raised);
        }
    }
    mLevels[index].mRaisedState = raised ? 1 : 2;
}

void cWallManager::SetVertexRaised(const LayerVertex *vertex, bool raised)
{
    const int32_t view = Toolbar()->View();
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        if (kind == kKindUnraised || kind == kKindFence ||
            (view == kViewWallsDown && (kind == kKindHalf || kind == kKindHalfHigh))) {
            continue;
        }
        WallKindSet &set = KindAt(vertex->level, kind);
        if (set.mWallGeometry) {
            set.mWallGeometry->UpdateVertexHeights(vertex, !raised);
            set.mNeedRebuild = true;
        }
    }
}

void cWallManager::SetSegmentRaised(const WallSegment *segment, bool raised)
{
    const int32_t view = Toolbar()->View();
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        if (kind == kKindUnraised || kind == kKindFence ||
            (view == kViewWallsDown && (kind == kKindHalf || kind == kKindHalfHigh))) {
            continue;
        }
        WallKindSet &set = KindAt(segment->from.level, kind);
        if (set.mWallGeometry) {
            set.mWallGeometry->UpdateWallHeights(segment, !raised);
            set.mNeedRebuild = true;
        }
    }
}

void cWallManager::PassWallChanges(const std::vector<WallSegment> *changes)
{
    std::map<int32_t, std::vector<WallSegment>> byLevel;
    for (const WallSegment &segment : *changes) {
        byLevel[segment.from.level].push_back(segment);
    }
    for (const auto &entry : byLevel) {
        for (int32_t kind = 0; kind < kKindCount; ++kind) {
            WallKindSet &set = KindAt(entry.first, kind);
            if (set.mWallGeometry) {
                set.mSegmentsChanged = true;
                set.mWallGeometry->MarkSegmentsChanged(&entry.second); // the level's own changes
            }
        }
    }
}

bool cWallManager::CanAddWalls(int32_t level, uint32_t count)
{
    if (level < World()->GetMinLevel() || level > World()->GetMaxLevel()) {
        return false;
    }
    WallKindSet &walls = KindAt(level, kKindWall);
    const bool wallsFit = walls.mWallGeometry ? walls.mWallGeometry->CanAddWalls(count) : true;
    bool halfWallsFit = true;
    WallKindSet &half = KindAt(level, kKindHalf);
    if (half.mWallGeometry) {
        halfWallsFit = half.mWallGeometry->CanAddWalls(count);
    }
    // ORIGINAL-BUG: 0x2ff4d9/0x2ff4f8 kind 5's answer overwrites kind 3's instead of joining it.
    WallKindSet &halfHigh = KindAt(level, kKindHalfHigh);
    if (halfHigh.mWallGeometry) {
        halfWallsFit = halfHigh.mWallGeometry->CanAddWalls(count);
    }
    return wallsFit && halfWallsFit;
}

bool cWallManager::GetLevelBounds(int32_t level, float *box)
{
    if (level < World()->GetMinLevel()) {
        return false;
    }
    // ORIGINAL-BUG: 0x2ff330: only the lower bound is checked; a level above the range indexes past the levels.
    WallKindSet &walls = KindAt(level, kKindWall);
    if (!walls.mShapeRef) {
        return false;
    }
    const nGZSceneGraph::cBoundBox bounds = walls.mShapeRef->GetBoundBox();
    std::memcpy(box, bounds.mMin, sizeof(bounds.mMin));
    std::memcpy(box + 3, bounds.mMax, sizeof(bounds.mMax));
    return true;
}

// ---- piece parameters ----

void cWallManager::SetWallParamA(float value)
{
    for (int32_t kind : kParamKinds) {
        const float scaled = (kind == kKindFence || kind == kKindHalfHigh) ? value * kFenceParamScale : value;
        for (LevelWalls &level : mLevels) {
            if (level.mKinds[kind].mWallGeometry) {
                level.mKinds[kind].mWallGeometry->SetPieceParamA(scaled);
            }
        }
        RefreshKind(kind);
    }
}

void cWallManager::SetWallParamC(float value)
{
    for (int32_t kind : kParamKinds) {
        const float shifted = kind == kKindHalfHigh ? value + kHalfHighParamOffset : value;
        for (LevelWalls &level : mLevels) {
            if (level.mKinds[kind].mWallGeometry) {
                level.mKinds[kind].mWallGeometry->SetPieceParamC(shifted);
            }
        }
        RefreshKind(kind);
    }
}

void cWallManager::SetSnowHeight(int32_t level, float height)
{
    if (mLevels.empty()) {
        return;
    }
    // ORIGINAL-BUG: 0x303180: the level is not range-checked, as in the original.
    WallKindSet &walls = mLevels[level - World()->GetMinLevel()].mKinds[kKindWall];
    if (walls.mWallGeometry) {
        walls.mWallGeometry->SetPieceParamB(height);
    }
    if (Toolbar()->View() != kViewWallsUp) {
        return;
    }
    cIPartitionManager *const partitions = World()->GetPartitions();
    for (const auto &entry : walls.mSegments[1]) {
        // The builders only look entries up or insert them (0x302370, 0x2fe950), so the iteration stays valid.
        const WallSegment segment = entry.first;
        uint32_t wallId = partitions->GetWallId(&segment);
        const uint8_t flag = worldcatalog::UnidentifiedQueryE(&wallId);
        RemoveSegmentPieces(&segment, kKindWall);
        AddSegmentPieces(&segment, kKindWall, flag);
    }
}

// ---- cutaway ----

void cWallManager::AddCutawayPoint(const nTSWorld::WorldPoint *point)
{
    if (mCutaway) {
        mCutaway->AddRequestedPoint(point);
    }
}

void cWallManager::ClearCutawayPoints()
{
    if (mCutaway) {
        mCutaway->ClearRequestedPoints();
    }
}

void cWallManager::SetUseCutawayPoints(bool use)
{
    if (mCutaway) {
        mCutaway->SetUseRequestedPoints(use);
    }
}

void cWallManager::ResetCutaway(int32_t level)
{
    if (mCutaway) {
        mCutaway->Reset(level);
    }
}

bool cWallManager::UsesCutawayPoints() { return mCutaway ? mCutaway->UsesRequestedPoints() : false; }

void cWallManager::UpdateObjectsOnWall(const WallSegment *segment, bool on)
{
    const int32_t panel = Toolbar()->PanelMode();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    worldmath::TileQuadrant quadrants;
    worldrect::SegmentToQuadrants(&quadrants, &segment->from.x);
    const WorldTile tile = TileOf(quadrants);
    cIWorldDB *const world = World();
    if (!world->IsInside(&tile)) {
        return;
    }
    const int32_t count = world->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(objects->FindObject(world->GetObjectAt(i, &tile, true)));
        if (object == nullptr || !object->IsKind9OrAttributeFlag400() || object->HasPlacementFlag12() ||
            !object->OwnsWallSegment(const_cast<WallSegment *>(segment)) ||
            (panel == kPanelBuild && object->IsKind8Or9())) {
            continue;
        }
        ObjectNodeRef node;
        if (object->QueryModelInterface(kObjectModelClass, kObjectModelIid, node.Out())) {
            node->SetOption(kObjectNodeOptionCutaway, on);
        }
    }
}

bool cWallManager::IsWallRunClear(const LayerVertex *from, const LayerVertex *to)
{
    const float dx = std::fabs(from->x - to->x);
    const float dy = std::fabs(from->y - to->y);
    std::set<RunTile> tiles;
    float run[4] = {}; // minX, minY, maxX, maxY

    // Every unit wall along the run, both of its sides.
    auto addStep = [&tiles](const WallSegment &step) {
        worldmath::TileQuadrant q;
        worldrect::SegmentToQuadrants(&q, &step.from.x);
        tiles.insert(RunTile{q.x, q.y, q.level});
        worldrect::ReversedSegmentToQuadrants(&q, &step.from.x);
        tiles.insert(RunTile{q.x, q.y, q.level});
    };

    if (dx > 0.0f && dy == 0.0f) {
        const float step = from->x > to->x ? -1.0f : 1.0f;
        for (int32_t i = 0; static_cast<float>(i) < dx; ++i) {
            const float x = from->x + step * static_cast<float>(i);
            addStep(WallSegment{LayerVertex{x, from->y, from->level}, LayerVertex{x + step, from->y, from->level}});
        }
        const LayerVertex &low = from->x > to->x ? *to : *from;
        const LayerVertex &high = from->x > to->x ? *from : *to;
        run[0] = low.x;
        run[1] = low.y - kRunClearance;
        run[2] = high.x;
        run[3] = high.y + kRunClearance;
    } else if (dx == 0.0f && dy > 0.0f) {
        const float step = from->y > to->y ? -1.0f : 1.0f;
        for (int32_t i = 0; static_cast<float>(i) < dy; ++i) {
            const float y = from->y + step * static_cast<float>(i);
            addStep(WallSegment{LayerVertex{from->x, y, from->level}, LayerVertex{from->x, y + step, from->level}});
        }
        const LayerVertex &low = from->y > to->y ? *to : *from;
        const LayerVertex &high = from->y > to->y ? *from : *to;
        run[0] = low.x - kRunClearance;
        run[1] = low.y;
        run[2] = high.x + kRunClearance;
        run[3] = high.y;
    }

    for (const RunTile &key : tiles) {
        WorldTile tile{};
        tile.x = key.x;
        tile.y = key.y;
        tile.level = key.level;
        const int32_t count = World()->CountObjects(&tile);
        for (int32_t i = 0; i < count; ++i) {
            auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &tile, 1));
            if (object == nullptr) {
                continue;
            }
            float position[3];
            int32_t notch = object->GetFacingNotch();
            object->GetFootprintRects(object->GetDefinitionKey(position), &notch); // fetched, never used
            ObjectNodeRef node;
            if (!object->QueryModelInterface(kObjectModelClass, kObjectModelIid, node.Out())) {
                continue;
            }
            float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
            nGZSceneGraph::GrowByShapeBounds(box, -1, node.Get(), node.Get());
            object->GetDefinitionKey(position);
            const float objMinX = box[0] + position[0];
            const float objMinY = box[1] + position[1];
            const float objMaxX = box[3] + position[0];
            const float objMaxY = box[4] + position[1];
            if (objMinX < objMaxX && objMinY < objMaxY && run[0] < run[2] && run[1] < run[3] && run[0] < objMaxX &&
                objMinX < run[2] && run[1] < objMaxY && objMinY < run[3]) {
                return false;
            }
        }
    }
    return true;
}

// ---- materials ----

uint32_t cWallManager::BuildWallMaterial(const char *wallpaper, const char *mask, bool highlight, int32_t page,
                                         bool pool, bool curved)
{
    if (wallpaper == nullptr || wallpaper[0] == '\0' || mask == nullptr || mask[0] == '\0') {
        return kNoMaterial;
    }
    cIMaterialManager *const materials = GetCachedQueriedObject();

    nGZSceneGraph::ShapeMaterialHandle wallHandle(wallpaper);
    // ORIGINAL-BUG: 0x2ffeb0: the two materials and the new definition are used unchecked, as in the original.
    auto *const wall = static_cast<cIMaterialDefinition *>(materials->GetInfo(wallHandle.mIndex).material);
    const char *const baseTexture = wall->FindProperty("stdMatBaseTextureName");
    const char *const baseParam = wall->FindProperty("stdMatBaseTextureParam");
    const char *const normalTexture = wall->FindProperty("stdMatNormalMapTextureName");
    const char *const normalParam = wall->FindProperty("stdMatNormalMapTextureParam");
    const char *const normalEnabled = wall->FindProperty("stdMatNormalMapTextureEnabled");
    const char *const causticsPass = wall->FindProperty("tsCausticsPass");
    const char *const renderStyle = wall->FindProperty("tsRenderStyle");

    nGZSceneGraph::ShapeMaterialHandle maskHandle(mask);
    auto *const maskDef = static_cast<cIMaterialDefinition *>(materials->GetInfo(maskHandle.mIndex).material);
    const char *const maskTexture = maskDef->FindProperty("stdMatBaseTextureName");
    const char *const maskParam = maskDef->FindProperty("stdMatBaseTextureParam");
    const char *mirror = maskDef->FindPropertyNoCase("tsMirrorWallMask");
    if (mirror == nullptr) {
        mirror = kFalseText;
    }

    cRZString name;
    name.Sprintf("%s%s%s_%d%s%s", wallpaper, mask, mirror, page, pool ? "PoolWall" : "",
                 curved ? "PoolWallCurved" : "");
    const char *highlightText = kFalseText;
    if (highlight) {
        name += "-highlight";
        highlightText = kTrueText;
    }

    if (materials->IsLoaded(name.ToChar())) {
        return materials->FindOrLoad(name.ToChar());
    }

    cRZAutoRefCount<cIMaterialDefinition> material;
    GZCOM()->GetClassObject(kMaterialDefinitionClass, cIMaterialDefinition::kIid, material.AsPPVoid());
    material->SetMaterialName(name.ToChar());
    material->SetMaterialType("WallpaperAndMask");
    const auto setIfAny = [&material](const char *property, const char *value) {
        if (value != nullptr) {
            material->SetProperty(property, value);
        }
    };
    setIfAny("wallpaperTextureName", baseTexture);
    setIfAny("wallpaperTextureParam", baseParam);
    setIfAny("wallpaperNormalMapTextureName", normalTexture);
    setIfAny("wallpaperNormalMapTextureParam", normalParam);
    setIfAny("wallpaperNormalMapTextureEnabled", normalEnabled);
    setIfAny("tsCausticsPass", causticsPass);
    setIfAny("tsRenderStyle", renderStyle);
    setIfAny("wallMaskTextureName", maskTexture);
    setIfAny("wallMaskTextureParam", maskParam);
    material->SetProperty("wallMaskMirrorFlag", mirror);
    material->SetProperty("wallHighlightOn", highlightText);
    if (curved) {
        material->SetProperty("PoolWallCurved", kTrueText);
    }
    if (page >= 0) {
        cRZString pageText;
        pageText.Sprintf("%d", page);
        material->SetProperty("page", pageText.ToChar());
    }
    return materials->AddMaterial(material.Get(), kMaterialSourceWall);
}

// ---- messages ----

bool cWallManager::DoMessage(void *message)
{
    if (message == nullptr) {
        return false;
    }
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMessage2StandardIid, msg.AsPPVoid())) {
        return false;
    }

    // ORIGINAL-BUG: 0x3006b0: every arm uses its message data without checking QueryInterface, as in the original.
    switch (msg->GetType()) {
    case kMsgFloorElevation: {
        // A floor corner moved: re-height every wall that ends at it, on its level and the one below.
        cRZAutoRefCount<nTSWorld::cFloorElevationChange> data;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cFloorElevationChange::kIid, data.AsPPVoid());
        const int32_t corners[2][3] = {{data->mX, data->mY, data->mLevel}, {data->mX, data->mY, data->mLevel - 1}};
        // ORIGINAL-BUG: 0x3006b0: the post graph is used unchecked (a missing vertex is checked), as in the original.
        cIWallGraph *const posts = World()->GetPartitions()->GraphForKind(kPostGraph);
        for (const auto &corner : corners) {
            float at[3];
            worldmath::TileToFloats(at, corner);
            cIWallVertex *const vertex = posts->FindVertex(at);
            if (vertex == nullptr) {
                continue;
            }
            const LayerVertex here = VertexAt(vertex->Position());
            cIWallEdge *const first = vertex->FirstEdge();
            cIWallEdge *edge = first;
            do {
                const WallSegment segment{here, VertexAt(edge->DestVertex()->Position())};
                RefreshWallHeights(&segment);
                edge = edge->OnextC();
            } while (edge != first);
        }
        break;
    }
    case kMsgWallAdded: {
        cRZAutoRefCount<nTSWorld::cWallAddSpec> data;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallAddSpec::kIid, data.AsPPVoid());
        uint32_t wallId = data->mId;
        if ((worldcatalog::IsKind0Or3(&wallId) || worldcatalog::IsFenceId(&wallId)) &&
            worldcatalog::UsesRoleGraphs(&wallId)) {
            AddWall(&data->mSegment, &wallId, &data->mNameA, &data->mNameB);
        }
        break;
    }
    case kMsgPatternChanged: {
        cRZAutoRefCount<nTSWorld::cWallPatternChange> data;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallPatternChange::kIid, data.AsPPVoid());
        // The message's pattern word is the world's interned pattern name.
        const char *pattern = nullptr;
        std::memcpy(&pattern, &data->mPatternId, sizeof(pattern));
        mPatternChanges.insert(WallPatternChange{data->mSegment, data->mFence, pattern});
        break;
    }
    case kMsgRoomChanged:
        mRooms.insert(static_cast<int16_t>(msg->GetData1()));
        break;
    case kMsgLevelRaised:
        SetLevelRaised(static_cast<int32_t>(msg->GetData1()), msg->GetData2() != 0);
        break;
    case kMsgWallRemoved: {
        cRZAutoRefCount<nTSWorld::cWallRemoveSpec> data;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallRemoveSpec::kIid, data.AsPPVoid());
        uint32_t wallId = data->mId;
        if ((worldcatalog::IsKind0Or3(&wallId) || worldcatalog::IsFenceId(&wallId)) &&
            worldcatalog::UsesRoleGraphs(&wallId)) {
            RemoveWall(&data->mSegment, wallId == kFenceWallId);
        }
        break;
    }
    default:
        break;
    }
    return true;
}

// ---- helpers ----

void cWallManager::Flush()
{
    ResetRooms();
    RebuildChanged();
    FinishFlush();
}

void cWallManager::ApplyCutouts()
{
    for (const auto &entry : mCutouts) {
        ApplyCutout(&entry.first, entry.second);
    }
    mCutouts.clear();
}

void cWallManager::ApplyPatternChanges()
{
    for (const WallPatternChange &change : mPatternChanges) {
        ApplyWallPattern(&change.mPattern, &change.mSegment, change.mFence);
    }
    mPatternChanges.clear();
}

void cWallManager::ResetRooms()
{
    if (mTagSubsetsByRoom) {
        for (int16_t room : mRooms) {
            RefreshRoom(static_cast<uint16_t>(room));
        }
    }
    mRooms.clear();
}

void cWallManager::RebuildChanged()
{
    for (LevelWalls &level : mLevels) {
        for (WallKindSet &set : level.mKinds) {
            if (set.mNeedRebuildA || set.mNeedRebuild) {
                // ORIGINAL-BUG: 0x303420: a flagged set without geometry crashes at 0x303480, as in the original.
                set.mGeometry->Rebuild();
                set.mNeedRebuildA = false;
                set.mNeedRebuild = false;
                set.mSegmentsChanged = false;
            } else if (set.mSegmentsChanged) {
                // ORIGINAL-BUG: 0x303420: wall geometry is used unchecked, as in the original.
                set.mWallGeometry->ClearChanged();
                set.mSegmentsChanged = false;
            }
        }
    }
}

void cWallManager::RemoveLevelsFromScene()
{
    // ORIGINAL-BUG: 0x2ffdd0: the system is used unchecked, as in the original.
    auto *const scene = static_cast<cISceneManager *>(mSystem->GetSceneManager());
    const int32_t last = scene->LastFrame();
    const int32_t first = scene->FirstFrame();
    const int32_t count = static_cast<int32_t>(mLevels.size());
    for (int32_t i = 0; i < count; ++i) {
        const int32_t frame = first + i;
        if (frame > last) {
            continue;
        }
        for (WallKindSet &set : mLevels[i].mKinds) {
            scene->RemoveNodeFromFrame(set.mShapeRef.Get(), frame);
            set.mShapeRef = nullptr;
        }
    }
    mLevels.clear();
}

// ---- pieces ----

namespace {

constexpr const char *kPartNames[] = {"side", "top", "vertex"}; // 0xdb7554
constexpr const char *kSolidMask = "wallSolid_mask";
constexpr const char *kTopMaterial = "wall_top";
constexpr const char *kVertexSubset = "vertex";
constexpr const char *kPoolSuffix = "PoolWall";
constexpr const char *kPracticalGroup = "Practical";
constexpr const char *kPropsGroup = "Props";
constexpr const char *kImposterGroup = "WallImposter";
constexpr const char *kWallsGroup = "Walls";
constexpr const char *kShadowMapGroup = "ShadowMap";

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint16_t kShapeRefFlags = 0x82;
constexpr uint32_t kSceneFlagBit = 0x13;
constexpr int32_t kLightMapTileSize = 64; // world units per light-map tile

// The key the light-map manager files a wall face under: the segment's six words.
WallKey KeyOf(const WallSegment &segment)
{
    return WallKey{segment.from.x, segment.from.y, static_cast<uint32_t>(segment.from.level),
                   segment.to.x,   segment.to.y,   static_cast<uint32_t>(segment.to.level)};
}

// The groups every piece but a plain side draws in.
void AddPropGroups(nGZSceneGraph::cIShape *shape, const char *subset)
{
    shape->AddRenderGroup(kPracticalGroup, subset);
    shape->AddRenderGroup(kPropsGroup, subset);
    shape->AddRenderGroup(kImposterGroup, subset);
}

// The name of the material a handle holds (the caller keeps the handle, so the material, until the name is bound).
const char *MaterialName(const nGZSceneGraph::ShapeMaterialHandle &handle)
{
    return GetCachedQueriedObject()->GetInfo(handle.mIndex).name;
}

nGZSceneGraph::ShapeMaterialHandle Handle(uint32_t material)
{
    return nGZSceneGraph::ShapeMaterialHandle(static_cast<int32_t>(material));
}

} // namespace

bool WallPieceLess::operator()(const WallPiece &a, const WallPiece &b) const
{
    return std::strcmp(a.mName.ToChar(), b.mName.ToChar()) < 0;
}

WallPiece &WallPiece::operator=(const WallPiece &other)
{
    mPart = other.mPart;
    mMaterial = static_cast<const cIGZString &>(other.mMaterial);
    mMask = static_cast<const cIGZString &>(other.mMask);
    mRoom = other.mRoom;
    mTileX = other.mTileX;
    mTileY = other.mTileY;
    mHighlight = other.mHighlight;
    mPage = other.mPage;
    mPool = other.mPool;
    mName = static_cast<const cIGZString &>(other.mName);
    return *this;
}

void WallPiece::SetMaterial(const char *material)
{
    mMaterial.FromChar(material);
    UpdateName();
}

void WallPiece::SetMask(const char *mask)
{
    mMask.FromChar(mask);
    UpdateName();
}

void WallPiece::SetRoom(const uint16_t *room)
{
    mRoom = *room;
    UpdateName();
}

void WallPiece::SetTile(int32_t x, int32_t y)
{
    mTileX = x;
    mTileY = y;
    UpdateName();
}

void WallPiece::SetPage(int32_t page)
{
    mPage = page;
    UpdateName();
}

void WallPiece::SetHighlight(bool highlight)
{
    mHighlight = highlight;
    UpdateName();
}

void WallPiece::SetPool()
{
    mPool = true;
    UpdateName();
}

void WallPiece::UpdateName()
{
    // The room prints signed (rooms 0x8000 and up, and "none", come out negative). Pool tops keep the plain name.
    // ORIGINAL-BUG: 0x3002e0: the part indexes the name table unchecked, as in the original (a default piece has -1).
    mName.Sprintf("%s_%s_%s_r%d_sX%d_sY%d_h%d_p%d%s", kPartNames[mPart], mMaterial.ToChar(), mMask.ToChar(),
                  static_cast<int32_t>(static_cast<int16_t>(mRoom)), mTileX, mTileY, mHighlight ? 1 : 0, mPage,
                  mPool && mPart != kTop ? kPoolSuffix : "");
}

cILightMapManager *cWallManager::LightMaps()
{
    // ORIGINAL-BUG: 0x2ff030/0x301fc0: the system and its light-map manager are used unchecked, as in the original.
    return static_cast<cILightMapManager *>(mSystem->GetLightMapManager());
}

void cWallManager::FilePiece(WallKindSet &set, const WallPiece &piece, const WallSegment &segment)
{
    set.mSegments[piece.mPart][segment] = piece;
    auto &pieces = set.mPieces[piece.mPart];
    if (pieces.find(piece) == pieces.end()) {
        set.mPieceSet.insert(piece);
    }
    pieces[piece].insert(segment);
}

void cWallManager::MakePiece(const WallSegment &segment, const char *material, WallKindSet &set, int32_t part)
{
    uint16_t room = worldstructure::RoomBehindWall(&segment.from.x, 0);
    const float midX = (segment.from.x + segment.to.x) * 0.5f;
    const float midY = (segment.to.y + segment.from.y) * 0.5f;
    const int32_t tileX = nTSWorld::roof::FloorToInt(midX) / kLightMapTileSize;
    const int32_t tileY = nTSWorld::roof::FloorToInt(midY) / kLightMapTileSize;

    WallPiece piece(part);
    piece.SetMaterial(material);
    piece.SetMask(kSolidMask);
    piece.SetRoom(&room);
    piece.SetTile(tileX, tileY);
    if (segment.from.level < 0) {
        piece.SetPool();
    }
    if (piece.mPart == WallPiece::kSide) {
        const WallKey key = KeyOf(segment);
        piece.SetPage(LightMaps()->AcquireWall(&key));
    }
    FilePiece(set, piece, segment);
}

void cWallManager::MakePieces(const WallSegment &segment, int32_t kind, const char *front, const char *back)
{
    WallKindSet &set = KindAt(segment.from.level, kind);
    MakePiece(segment, front, set, WallPiece::kSide);
    MakePiece(Reversed(segment), back, set, WallPiece::kSide);
    MakePiece(segment, kTopMaterial, set, WallPiece::kTop);
}

void cWallManager::ForgetSegment(const WallSegment &segment, WallKindSet &set, int32_t side)
{
    // The piece stays filed until the end: it is the key the piece map is searched with.
    const WallPiece &piece = set.mSegments[side][segment];
    auto &pieces = set.mPieces[side];
    WallKindSet::SegmentSet &walls = pieces[piece];
    walls.erase(segment);
    if (walls.empty()) {
        pieces.erase(piece);
    }
    set.mSegments[side].erase(segment);
    if (side == WallPiece::kSide) {
        const WallKey key = KeyOf(segment);
        LightMaps()->ReleaseWall(&key);
    }
}

void cWallManager::RemovePiece(const WallSegment &segment, WallKindSet &set, int32_t side)
{
    const auto found = set.mSegments[side].find(segment);
    if (found == set.mSegments[side].end()) {
        return;
    }
    // ORIGINAL-BUG: 0x302370: the kind's wall geometry is used unchecked, as in the original.
    if (side == WallPiece::kSide) {
        set.mWallGeometry->RemoveSide(&segment, found->second.mName.ToChar());
    } else {
        set.mWallGeometry->RemoveTop(&segment, found->second.mName.ToChar());
    }
}

void cWallManager::AddPiece(const WallSegment &segment, WallKindSet &set, int32_t side, int32_t flag,
                            const WallSegment *ignored)
{
    const WallPiece &piece = set.mSegments[side][segment];
    // ORIGINAL-BUG: 0x2fefe0: the kind's wall geometry is used unchecked, as in the original.
    if (side == WallPiece::kSide) {
        set.mWallGeometry->AddSide(&segment, flag, piece.mName.ToChar(), ignored);
    } else {
        set.mWallGeometry->AddTop(&segment, flag, piece.mName.ToChar(), ignored);
    }
}

// ---- builders ----

void cWallManager::AddWallGeometry(const WallSegment *segment, const uint32_t *wallId, const char *const *front,
                                   const char *const *back, bool now)
{
    if (!worldcatalog::IsKind0Or3(wallId) && !worldcatalog::IsFenceId(wallId)) {
        return;
    }
    worldmath::TileQuadrant frontQuadrant;
    worldrect::SegmentToQuadrants(&frontQuadrant, &segment->from.x);
    worldmath::TileQuadrant backQuadrant;
    worldrect::ReversedSegmentToQuadrants(&backQuadrant, &segment->from.x);
    cIWorldDB *const world = World();
    const WorldTile frontTile = TileOf(frontQuadrant);
    const WorldTile backTile = TileOf(backQuadrant);
    if (!world->IsInside(&frontTile) && !world->IsInside(&backTile)) {
        return;
    }

    const uint8_t flag = worldcatalog::UnidentifiedQueryE(wallId);
    int32_t kind = kKindUnraised;
    if (worldcatalog::HasGraphRole2(wallId)) {
        kind = kKindRole2;
    } else if (worldcatalog::HasGraphRole1(wallId)) {
        kind = kKindWall;
    } else if (worldcatalog::IsKind3(wallId)) {
        kind = worldheights::SegmentOnDeckFoundation(&segment->from.x) ? kKindHalfHigh : kKindHalf;
    } else if (worldcatalog::IsFenceId(wallId)) {
        kind = kKindFence;
    }
    const char *const frontMaterial = PatternMaterialName(front);
    const char *const backMaterial = PatternMaterialName(back);

    MakePieces(*segment, kind, frontMaterial, backMaterial);
    AddSegmentPieces(segment, kind, flag);
    if (now) {
        RemoveSegmentLighting(segment, kind, 1);
    } else {
        // ORIGINAL-BUG: 0x2fee00: the kind's wall geometry is used unchecked, as in the original.
        WallKindSet &set = KindAt(segment->from.level, kind);
        set.mWallGeometry->AddVertexPiece(&segment->from, nullptr);
        set.mWallGeometry->AddVertexPiece(&segment->to, nullptr);
    }
}

void cWallManager::AddSegmentPieces(const WallSegment *segment, int32_t kind, uint8_t flag)
{
    WallKindSet &set = KindAt(segment->from.level, kind);
    AddPiece(*segment, set, WallPiece::kSide, flag, nullptr);
    AddPiece(Reversed(*segment), set, WallPiece::kSide, flag, nullptr);
    AddPiece(*segment, set, WallPiece::kTop, flag, nullptr);
    set.mNeedRebuildA = true;
}

void cWallManager::RemoveSegmentPieces(const WallSegment *segment, int32_t kind)
{
    WallKindSet &set = KindAt(segment->from.level, kind);
    RemovePiece(*segment, set, WallPiece::kSide);
    RemovePiece(Reversed(*segment), set, WallPiece::kSide);
    RemovePiece(*segment, set, WallPiece::kTop);
    set.mNeedRebuildA = true;
}

void cWallManager::RemoveSegmentRecords(const WallSegment *segment, int32_t kind)
{
    WallKindSet &set = KindAt(segment->from.level, kind);
    ForgetSegment(Reversed(*segment), set, WallPiece::kSide);
    ForgetSegment(*segment, set, WallPiece::kSide);
    ForgetSegment(*segment, set, WallPiece::kTop);
}

void cWallManager::RemoveSegmentLighting(const WallSegment *segment, int32_t kind, int32_t flags)
{
    WallKindSet &set = KindAt(segment->from.level, kind);
    // ORIGINAL-BUG: 0x301b80: the wall and, below, each neighbour are looked up in the graph unchecked, as in the
    // original.
    cIWallEdge *const edge = mGraphs[kind]->FindWall(&segment->from.x)->EdgeAtC(0);
    cIWorldDB *const world = World();
    const WallSegment *const ignored = flags != 0 ? nullptr : segment;

    // The walls leaving either end, both ways round.
    cIWallEdge *const neighbours[] = {edge->RotOnextInvRotC(), edge->OnextC(), edge->InvRotOnextInvRotC(),
                                      edge->SymOnextC()};
    for (cIWallEdge *const neighbour : neighbours) {
        if (neighbour == edge || neighbour == edge->SymC()) {
            continue;
        }
        const LayerVertex to = VertexAt(neighbour->DestVertex()->Position());
        WallSegment wall{VertexAt(neighbour->Vertex()->Position()), to};
        uint32_t wallId = kind == kKindFence ? kFenceWallId : world->GetPartitions()->GetWallId(&wall);
        const uint8_t flag = worldcatalog::UnidentifiedQueryE(&wallId);
        RemovePiece(wall, set, WallPiece::kSide);
        AddPiece(wall, set, WallPiece::kSide, flag, ignored);
        // The top is filed under the wall's own direction in the graph.
        if (mGraphs[kind]->FindWall(&wall.from.x)->EdgeAtC(0) != neighbour) {
            wall = Reversed(wall);
        }
        RemovePiece(wall, set, WallPiece::kTop);
        AddPiece(wall, set, WallPiece::kTop, flag, ignored);
    }
    // ORIGINAL-BUG: 0x301b80: the kind's wall geometry is used unchecked, as in the original.
    set.mWallGeometry->AddVertexPiece(&segment->from, ignored);
    set.mWallGeometry->AddVertexPiece(&segment->to, ignored);
}

void cWallManager::RefreshKind(int32_t kind)
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    for (LevelWalls &level : mLevels) {
        // Re-piecing only finds or adds entries (0x302370, 0x2fefe0), so the iteration stays valid.
        for (const auto &entry : level.mKinds[kind].mSegments[WallPiece::kTop]) {
            const WallSegment segment = entry.first;
            uint32_t wallId = kind == kKindFence ? kFenceWallId : partitions->GetWallId(&segment);
            const uint8_t flag = worldcatalog::UnidentifiedQueryE(&wallId);
            RemoveSegmentPieces(&segment, kind);
            AddSegmentPieces(&segment, kind, flag);
        }
    }
}

void cWallManager::UpdateWallSide(const WallSegment *segment, int32_t kind, int32_t side, const char *material,
                                  const char *mask, const uint16_t *room, const bool *highlight)
{
    WallKindSet &set = KindAt(segment->from.level, kind);
    const auto found = set.mSegments[side].find(*segment);
    if (found == set.mSegments[side].end()) {
        return;
    }
    WallPiece &piece = found->second;
    const WallPiece before = piece;
    if (material != nullptr) {
        piece.SetMaterial(material);
    }
    if (mask != nullptr) {
        piece.SetMask(mask);
    }
    if (room != nullptr) {
        piece.SetRoom(room);
    }
    if (highlight != nullptr) {
        piece.SetHighlight(*highlight);
    }
    const WallPiece after = piece;

    // ORIGINAL-BUG: 0x2ffbd0: the kind's wall geometry is used unchecked, as in the original.
    if (side == WallPiece::kSide) {
        set.mWallGeometry->MoveSide(segment, before.mName.ToChar(), after.mName.ToChar());
    } else {
        set.mWallGeometry->MoveTop(segment, before.mName.ToChar(), after.mName.ToChar());
    }

    auto &pieces = set.mPieces[side];
    // ORIGINAL-BUG: 0x2ffbd0: the old piece's entry is used without checking the search, as in the original.
    const auto old = pieces.find(before);
    old->second.erase(*segment);
    if (old->second.empty()) {
        pieces.erase(old);
    }
    if (pieces.find(after) == pieces.end()) {
        set.mPieceSet.insert(after);
    }
    pieces[after].insert(*segment);
    set.mNeedRebuildA = true;
}

void cWallManager::ApplyCutout(const WallSegment *segment, const char *name)
{
    if (!World()->GetPartitions()->HasWallSegment(segment)) {
        return;
    }
    const char *const mask = name != nullptr ? name : kSolidMask;
    for (int32_t kind : {kKindWall, kKindRole2}) {
        UpdateWallSide(segment, kind, WallPiece::kSide, nullptr, mask, nullptr, nullptr);
        UpdateWallSide(segment, kind, WallPiece::kTop, nullptr, mask, nullptr, nullptr);
    }
}

void cWallManager::RefreshWallHeights(const WallSegment *segment)
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    uint32_t wallId = partitions->GetWallId(segment);
    if (!worldcatalog::IsKind0Or3(&wallId) && !worldcatalog::IsFenceId(&wallId)) {
        return;
    }
    if (!worldcatalog::UsesRoleGraphs(&wallId)) {
        return;
    }
    const uint8_t flag = worldcatalog::UnidentifiedQueryE(&wallId);
    const WallSegment wall = partitions->WallSegmentOf(segment);
    World()->GetMinLevel(); // the original reads the lowest level here and never uses it
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        // ORIGINAL-BUG: 0x303820: each kind's graph is used unchecked, as in the original.
        if (mGraphs[kind]->FindWall(&wall.from.x)) {
            RemoveSegmentPieces(&wall, kind);
            AddSegmentPieces(&wall, kind, flag);
        }
    }
}

void cWallManager::RefreshRoom(uint16_t room)
{
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        cIWallGraph *const graph = mGraphs[kind].Get();
        if (graph == nullptr) {
            continue;
        }
        const uint32_t count = graph->SectionCount();
        for (uint32_t i = 0; i < count; ++i) {
            nTSWorld::cIWallSection *const section = graph->SectionAt(i);
            if (section == nullptr) {
                continue;
            }
            // ORIGINAL-BUG: 0x3034c0: the section's edge and its vertices are used unchecked, as in the original.
            cIWallEdge *const edge = section->EdgeAtC(0);
            const LayerVertex from = VertexAt(edge->Vertex()->Position());
            const LayerVertex to = VertexAt(edge->DestVertex()->Position());
            WallKindSet &set = KindAt(from.level, kind);
            const WallSegment sides[] = {{from, to}, {to, from}};
            for (const WallSegment &side : sides) {
                // A side not filed yet is filed as a default piece by the room check, as in the original.
                if (worldstructure::RoomBehindWall(&side.from.x, 0) == room &&
                    set.mSegments[WallPiece::kSide][side].mRoom != room) {
                    UpdateWallSide(&side, kind, WallPiece::kSide, nullptr, nullptr, &room, nullptr);
                }
            }
        }
    }
}

// ---- levels' nodes and materials ----

void cWallManager::BuildLevel(int32_t level)
{
    for (int32_t kind = 0; kind < kKindCount; ++kind) {
        WallKindSet &set = KindAt(level, kind);
        set.mShapeRef = nullptr;
        GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, set.mShapeRef.AsPPVoid());
        set.mShape = nullptr;
        GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, set.mShape.AsPPVoid());
        // ORIGINAL-BUG: 0x300350: the new nodes are used unchecked, as in the original.
        set.mShapeRef->AddShape(set.mShape.Get());
        if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
            scene->AddNodeToFrame(set.mShapeRef.Get(), level);
        }
        set.mShapeRef->SetShapeFlags(kShapeRefFlags);
        nGZSceneGraph::SetFlagInTree(set.mShapeRef.Get(), kSceneFlagBit, 1);
        cRZString tag;
        tag.Sprintf("wall%08x", level);
        nGZSceneGraph::SetNodeTag(set.mShapeRef.Get(), tag.ToChar());

        set.mWallGeometry = nullptr;
        GZCOM()->GetClassObject(cWallGeometryNode::kTypeId, cIWallGeometryNode::kIid, set.mWallGeometry.AsPPVoid());
        set.mGeometry = nullptr;
        set.mWallGeometry->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, set.mGeometry.AsPPVoid());
        set.mShape->AddPart(set.mGeometry.Get(), 0);

        cIWallGeometryNode *const geometry = set.mWallGeometry.Get();
        geometry->Initialize();
        geometry->SetName(kVertexSubset);
        switch (kind) {
        case kKindWall:
            geometry->SetPieceFlag(false);
            break;
        case kKindUnraised:
            geometry->SetPieceParamA(0.0f);
            geometry->SetPieceParamC(0.0f);
            geometry->SetPieceFlag(true);
            geometry->SetPieceParamD(4);
            break;
        case kKindRole2:
            geometry->SetPieceFlag(false);
            geometry->SetPieceParamD(2);
            break;
        case kKindHalf:
            geometry->SetPieceFlag(false);
            geometry->SetPieceParamD(0);
            break;
        case kKindFence:
            geometry->SetPieceFlag(true);
            geometry->SetPieceParamD(5);
            geometry->SetPieceParamA(0.1f);
            break;
        case kKindHalfHigh:
            geometry->SetPieceFlag(false);
            geometry->SetPieceParamD(0);
            geometry->SetPieceParamC(0.75f);
            geometry->SetPieceParamA(0.1f);
            break;
        default:
            break;
        }
        geometry->SetWallGraph(static_cast<nTSWorld::cWallGraph *>(mGraphs[kind].Get()), level);
    }
}

void cWallManager::AddVertexMaterial(WallKindSet &set)
{
    nGZSceneGraph::cIShape *const shape = set.mShape.Get();
    const nGZSceneGraph::ShapeMaterialHandle material =
        Handle(BuildWallMaterial(kTopMaterial, kSolidMask, false, -1, false, false));
    shape->BindMaterial(MaterialName(material), kVertexSubset);
    shape->SetSubsetWord(0, kVertexSubset);
    AddPropGroups(shape, kVertexSubset);
}

void cWallManager::FinishFlush()
{
    for (LevelWalls &level : mLevels) {
        for (int32_t kind = 0; kind < kKindCount; ++kind) {
            WallKindSet &set = level.mKinds[kind];
            // ORIGINAL-BUG: 0x300fc0: the kind's shape and wall geometry are used unchecked, as in the original.
            nGZSceneGraph::cIShape *const shape = set.mShape.Get();
            for (const WallPiece &piece : set.mPieceSet) {
                const char *const subset = piece.mName.ToChar();
                shape->SetSubsetWord(SkySampleKey(mTagSubsetsByRoom ? piece.mRoom : 0), subset);
                if (kind == kKindUnraised) {
                    shape->BindMaterial(piece.mMaterial.ToChar(), subset);
                    AddPropGroups(shape, subset);
                } else {
                    const uint32_t material =
                        BuildWallMaterial(piece.mMaterial.ToChar(), piece.mMask.ToChar(), piece.mHighlight,
                                          piece.mPage, piece.mPool && piece.mPart != WallPiece::kTop, false);
                    shape->BindMaterial(MaterialName(Handle(material)), subset);
                    if (piece.mPart != WallPiece::kSide) {
                        AddPropGroups(shape, subset);
                    } else {
                        shape->AddRenderGroup(kWallsGroup, subset);
                    }
                }
                if (piece.mPool) {
                    shape->AddRenderGroup(kShadowMapGroup, subset);
                }
            }
            set.mPieceSet.clear();
            if (kind == kKindUnraised) {
                continue;
            }
            if (!set.mWallGeometry->HasVertexPieces()) {
                set.mVertexMaterialAdded = false;
            } else if (!set.mVertexMaterialAdded) {
                AddVertexMaterial(set);
                set.mVertexMaterialAdded = true;
            }
        }
    }
}

} // namespace nTSSG
