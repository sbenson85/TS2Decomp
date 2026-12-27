// nTSSG::cWallCutawayManager (lane 261212h, world-lot WL-W2a): see the header.
#include "sg/cWallCutawayManager.h"

#include "compgeom/CompGeom.h" // Vec3
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "compgeom/Frames.h" // FrameMath
#include "compgeom/Rigid.h"  // Dot87
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cIGZFrameWork.h"
#include "sg/cWallManager.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGNodeInterfaces.h"    // cICompositionTreeNode, cRigidTransform
#include "sg/SgSystemService.h"     // GetCachedStateService
#include "sg/cILocomotable.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cSceneManager.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h" // RoomBehindWall
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <new>

namespace nTSSG {

static_assert(sizeof(cWallCutawayManager) == cWallCutawayManager::kSize, "cWallCutawayManager size");
static_assert(offsetof(cWallCutawayManager, mRefCount) == 0x04, "mRefCount");
static_assert(offsetof(cWallCutawayManager, mMessageIds) == 0x08, "mMessageIds");
static_assert(offsetof(cWallCutawayManager, mWallManager) == 0x10, "mWallManager");
static_assert(offsetof(cWallCutawayManager, mCutVertices) == 0x14, "mCutVertices");
static_assert(offsetof(cWallCutawayManager, mLevelWalls) == 0x1c, "mLevelWalls");
static_assert(offsetof(cWallCutawayManager, mCutWalls) == 0x24, "mCutWalls");
static_assert(offsetof(cWallCutawayManager, mOccludingWalls) == 0x2c, "mOccludingWalls");
static_assert(offsetof(cWallCutawayManager, mCandidateWalls) == 0x34, "mCandidateWalls");
static_assert(offsetof(cWallCutawayManager, mRecentRooms) == 0x3c, "mRecentRooms");
static_assert(offsetof(cWallCutawayManager, mMemorySize) == 0x50, "mMemorySize");
static_assert(offsetof(cWallCutawayManager, mCutawayOutside) == 0x54, "mCutawayOutside");
static_assert(offsetof(cWallCutawayManager, mSimPosition) == 0x58, "mSimPosition");
static_assert(offsetof(cWallCutawayManager, mSimPositionValid) == 0x64, "mSimPositionValid");
static_assert(offsetof(cWallCutawayManager, mSecondPosition) == 0x68, "mSecondPosition");
static_assert(offsetof(cWallCutawayManager, mSecondPositionValid) == 0x74, "mSecondPositionValid");
static_assert(offsetof(cWallCutawayManager, mRequestedPoints) == 0x78, "mRequestedPoints");
static_assert(offsetof(cWallCutawayManager, mCameraFrame) == 0x84, "mCameraFrame");
static_assert(offsetof(cWallCutawayManager, mCameraFrameValid) == 0xb8, "mCameraFrameValid");
static_assert(offsetof(cWallCutawayManager, mSimMoved) == 0xb9, "mSimMoved");
static_assert(offsetof(cWallCutawayManager, mRequestsChanged) == 0xba, "mRequestsChanged");
static_assert(offsetof(cWallCutawayManager, mCameraMoved) == 0xbb, "mCameraMoved");
static_assert(offsetof(cWallCutawayManager, mRoomsReset) == 0xbc, "mRoomsReset");
static_assert(offsetof(cWallCutawayManager, mUseRequestedPoints) == 0xbd, "mUseRequestedPoints");
static_assert(offsetof(cWallCutawayManager, mWallsChanged) == 0xbe, "mWallsChanged");
static_assert(offsetof(cWallCutawayManager, mCutawayForSelectedSim) == 0xbf, "mCutawayForSelectedSim");
static_assert(sizeof(std::deque<uint16_t>) == 0x14, "MSVC 14.40 deque");
static_assert(sizeof(nGZCompGeom::Vec3) == 12, "the cut position");

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
// The flags word of a fresh transform (the constructor stores only this word of mCameraFrame).
constexpr uint32_t kCameraFrameFlags = 0x1f;
// The toolbar's view while walls are cut away (the only view Update works in).
constexpr int32_t kCutawayView = 1;
// The partition manager's graph whose walls are never collected (GraphForKind kind 9).
constexpr int32_t kExcludedGraphKind = 9;
// The graph the cut walls are looked up and seen through (GraphForKind kind 3).
constexpr int32_t kWallGraphKind = 3;
// The room kind every room lookup asks for (GetRoomAtPosition, RoomBehindWall).
constexpr int32_t kRoomKind = 0;
// How far around an outdoor requested point the open ground counts (CutAroundPoints passes 2.0f).
constexpr float kOutdoorCutRadius = 2.0f;
// TrackCamera's frame: the offset bit (SetRotation then adds the rotation bit).
constexpr uint32_t kOffsetFrameFlag = 1;

constexpr const char *kCutawayOutsideProperty = "cutawayOutside";
constexpr const char *kCutawayMemorySizeProperty = "cutawayMemorySize";
constexpr const char *kCutawayForSelectedSimProperty = "cutawayForSelectedSim";

struct FrameworkServiceRef : ScopedRef {
    FrameworkServiceRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(serviceId, iid, &mObject);
    }
    ~FrameworkServiceRef() { ReleaseObject(); }
    FrameworkServiceRef(const FrameworkServiceRef &) = delete;
    FrameworkServiceRef &operator=(const FrameworkServiceRef &) = delete;
};

using nTSWorld::LayerVertex;
using nTSWorld::WallSegment;

WallSegment Reversed(const WallSegment &segment) { return WallSegment{segment.to, segment.from}; }

// Which side of the wall the eye is on, for the wall running from `tail` to `head`: the cross product
// (start - eye) x direction, with the wall's start as seen from the eye (positive: the eye is on the wall's left).
float SideOfEye(const WallSegment &segment, const float *eye, const LayerVertex &head, const LayerVertex &tail)
{
    const float dx = head.x - tail.x;
    const float dy = head.y - tail.y;
    return (segment.from.y - eye[1]) * -dx + (segment.from.x - eye[0]) * dy;
}

// A wall vertex's position as a layer vertex (x and y floats, then the level word).
LayerVertex VertexAt(nTSWorld::cIWallVertex *vertex)
{
    LayerVertex position;
    std::memcpy(&position, vertex->Position(), sizeof(position));
    return position;
}

// A wall end on the ground: a light for VisibleWalls.
nTSWorld::LightPoint GroundPoint(const LayerVertex &vertex)
{
    float ground[3];
    worldmath::WithGroundHeight(ground, &vertex.x);
    return nTSWorld::LightPoint{ground[0], ground[1], ground[2]};
}

// The length of a vector: the float sum ((x x + y y) + z z) square-rooted in double.
float Length(const float *v) { return static_cast<float>(std::sqrt(static_cast<double>(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]))); }

// 0x7de900 (__cdecl; WorldUtils::ClampTileBoxToWorld): a box corner kept inside the world: x in minX..maxX + 1, y in
// minY..maxY + 1 (corners, so one past the last tile), the level in minLevel..maxLevel.
void ClampTileBoxToWorld(worlditer::TileCoord *tile)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t minX = world->GetMinX();
    const int32_t minY = world->GetMinY();
    const int32_t maxX = world->GetMaxX();
    const int32_t maxY = world->GetMaxY();
    const int32_t minLevel = world->GetMinLevel();
    const int32_t maxLevel = world->GetMaxLevel();
    if (tile->x < minX) tile->x = minX;
    if (tile->x > maxX + 1) tile->x = maxX + 1;
    if (tile->y < minY) tile->y = minY;
    if (tile->y > maxY + 1) tile->y = maxY + 1;
    if (tile->level < minLevel) tile->level = minLevel;
    if (tile->level > maxLevel) tile->level = maxLevel;
}

// 0x1a59b0 (__cdecl): two 3x3 matrices nearly equal element by element (NearlyEqual(a[i], b[i]), in order).
bool MatricesNearlyEqual(const float *a, const float *b)
{
    for (int i = 0; i < 9; ++i) {
        if (!nGZCompGeom::NearlyEqual(a[i], b[i])) return false;
    }
    return true;
}

// Whether any of the four tiles around a tile corner has a room on the quadrant facing the corner.
bool CornerTouchesRoom(nTSWorld::cIPartitionManager *partitions, worlditer::TileEdgeIterator *around)
{
    for (around->index = 0; around->index < 4; ++around->index) {
        worlditer::TileCoordQuadrant side;
        around->Get(&side);
        const worldmath::TileQuadrant quadrant{side.x, side.y, side.level, side.quadrant};
        float centre[3];
        worldmath::QuadrantCentre(centre, &quadrant);
        if (partitions->GetRoomAtPosition(centre, kRoomKind, false) != 0) return true;
    }
    return false;
}

nTSSG::cISceneManager *SceneManager()
{
    return static_cast<cITSSGSystemSceneManager *>(GetCachedStateService())->GetSceneManager();
}

// The eye: the translation of the camera's view (the scene's viewer when `camera` is null).
void EyePosition(float *eye, nGZSceneGraph::cIViewerRefNode *camera)
{
    if (!camera) camera = SceneManager()->GetViewer();
    nGZSceneGraph::cRigidTransform view;
    const nGZSceneGraph::cRigidTransform *const placed = camera->GetView(&view, 0);
    std::memcpy(eye, placed->Translation(), 3 * sizeof(float));
}

} // namespace

cWallCutawayManager *__fastcall cWallCutawayManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cWallCutawayManager;
}

cWallCutawayManager::cWallCutawayManager()
{
    mCameraFrame.mFlags = kCameraFrameFlags;
    mMessageIds.insert(kRoomsResetMessage);
    mMessageIds.insert(kWallsChangedMessageA);
    mMessageIds.insert(kWallsChangedMessageB);
}

cWallCutawayManager::~cWallCutawayManager() noexcept
{
    ClearRequestedPoints();
}

bool cWallCutawayManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out || iid != kUnknownIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cWallCutawayManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cWallCutawayManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid())) {
        return false;
    }
    switch (data->GetType()) {
    case kRoomsResetMessage:
        mRecentRooms.clear();
        mRoomsReset = true;
        break;
    case kWallsChangedMessageA:
    case kWallsChangedMessageB:
        mWallsChanged = true;
        break;
    case kCutawayOutsideMessage:
        if (data->HasData2()) mCutawayOutside = static_cast<const gz::AnyBoolean *>(data->GetVoid2())->mValue != 0;
        break;
    case kCutawayForSelectedSimMessage:
        if (data->HasData2()) {
            mCutawayForSelectedSim = static_cast<const gz::AnyBoolean *>(data->GetVoid2())->mValue != 0;
        }
        break;
    case kCutawayMemorySizeMessage:
        if (data->HasData2()) mMemorySize = static_cast<const gz::AnyUint32 *>(data->GetVoid2())->mValue;
        break;
    default:
        break;
    }
    return true;
}

bool cWallCutawayManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    FrameworkServiceRef propMgr(kPropertyServiceId, cIGZPropertyManagerString::kIid);
    auto *const properties = static_cast<cIGZPropertyManagerString *>(propMgr.mObject);
    {
        const GZServiceString key(kCutawayOutsideProperty);
        gz::AnyBoolean defaultValue(1);
        properties->AddNotification(target, kCutawayOutsideMessage, &key, &defaultValue);
    }
    {
        const GZServiceString key(kCutawayMemorySizeProperty);
        gz::AnyUint32 defaultValue(kDefaultMemorySize);
        properties->AddNotification(target, kCutawayMemorySizeMessage, &key, &defaultValue);
    }
    {
        const GZServiceString key(kCutawayForSelectedSimProperty);
        gz::AnyBoolean defaultValue(1);
        properties->AddNotification(target, kCutawayForSelectedSimMessage, &key, &defaultValue);
    }
    return true;
}

bool cWallCutawayManager::Shutdown()
{
    cIGZMessageTarget2 *const target = this;
    FrameworkServiceRef propMgr(kPropertyServiceId, cIGZPropertyManagerString::kIid);
    auto *const properties = static_cast<cIGZPropertyManagerString *>(propMgr.mObject);
    {
        const GZServiceString key(kCutawayOutsideProperty);
        properties->RemoveNotification(target, kCutawayOutsideMessage, &key);
    }
    {
        const GZServiceString key(kCutawayMemorySizeProperty);
        properties->RemoveNotification(target, kCutawayMemorySizeMessage, &key);
    }
    {
        const GZServiceString key(kCutawayForSelectedSimProperty);
        properties->RemoveNotification(target, kCutawayForSelectedSimMessage, &key);
    }
    mMessageIds.RemoveNotifications(target, nullptr);
    return true;
}

void cWallCutawayManager::SetWallManager(nTSSG::cIWallManager *manager) { mWallManager = manager; }

void cWallCutawayManager::AddRequestedPoint(const nTSWorld::WorldPoint *point)
{
    if (worldsvc::CachedWorldDB()->IsInWorldPoint(point)) {
        mRequestedPoints.push_back(*point);
        mRequestsChanged = true;
    }
}

void cWallCutawayManager::ClearRequestedPoints()
{
    mRequestedPoints.clear();
    mRequestsChanged = true;
}

void cWallCutawayManager::SetUseRequestedPoints(bool use) { mUseRequestedPoints = use; }

void cWallCutawayManager::Reset(int32_t level)
{
    RestoreCutWalls(level);
    mRecentRooms.clear();
    mSimPositionValid = false;
    mSecondPositionValid = false;
    mCameraFrameValid = false;
    ResetChangeFlags();
}

void cWallCutawayManager::Update(nGZSceneGraph::cIViewerRefNode *camera)
{
    // Narrowed: the main toolbar exists (the original reads its view unchecked at 0x3cdac9).
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar->View() != kCutawayView) return;
    TrackSelectedSim();
    TrackCamera(camera);
    if (!AnyChange()) return;

    const int32_t level = toolbar->Level();
    CollectLevelWalls(level);
    if (mUseRequestedPoints) {
        PointList points;
        for (const nTSWorld::WorldPoint &point : mRequestedPoints) {
            if (point.level == level) points.push_back(point);
        }
        CutAroundPoints(&points);
    } else {
        // Off the selected Sim's level (or with no Sim, or "cutawayForSelectedSim" off) the cut is around nothing:
        // the original passes a zeroed static point with the flag clear. CutAroundPosition (0x3cd470) reads the
        // position only when hasPosition is set (cmp byte [ebp+8], 0 at 0x3cd777; je at 0x3cd78d).
        nGZCompGeom::Vec3 position{};
        bool hasPosition = false;
        if (mCutawayForSelectedSim && mSimPositionValid && mSimPosition.level == level) {
            worldmath::WithGroundHeight(&position.x, &mSimPosition.x);
            hasPosition = true;
        }
        CutAroundPosition(hasPosition, position, camera);
    }
    ApplyCuts();
    ResetChangeFlags();
}

bool cWallCutawayManager::UsesRequestedPoints() { return mUseRequestedPoints; }

void cWallCutawayManager::Clear()
{
    mCutVertices.clear();
    mCutWalls.clear();
    ClearRequestedPoints();
    mRecentRooms.clear();
    mSimPositionValid = false;
    mSecondPositionValid = false;
    mCameraFrameValid = false;
    ResetChangeFlags();
}

void cWallCutawayManager::ResetChangeFlags()
{
    mSimMoved = false;
    mRequestsChanged = false;
    mCameraMoved = false;
    mRoomsReset = false;
    mWallsChanged = false;
}

bool cWallCutawayManager::AnyChange() const
{
    return mSimMoved || mCameraMoved || mWallsChanged || mRoomsReset || mRequestsChanged;
}

void cWallCutawayManager::CollectLevelWalls(int32_t level)
{
    mLevelWalls.clear();
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    // Narrowed: the graph of kind 9 exists (the original calls FindWall on it unchecked, 0x3ccc68).
    nTSWorld::cIWallGraph *const excluded = partitions->GraphForKind(kExcludedGraphKind);
    const int32_t count = static_cast<int32_t>(partitions->SegmentCount() - partitions->FenceCount());
    for (int32_t i = 0; i < count; ++i) {
        const nTSWorld::WallSegment segment = partitions->GetSegment(static_cast<uint32_t>(i));
        if (excluded->FindWall(&segment.from.x)) continue;
        if (segment.from.level != level) continue;
        const uint32_t wallId = partitions->GetWallId(&segment);
        // UNKNOWN: what the catalog entry's yes/no slot 27 (0x7ef940) says of the wall; a wall answering no is left out.
        if (!worldcatalog::UnidentifiedQueryC(&wallId)) continue;
        mLevelWalls.insert(segment);
    }
    mCandidateWalls = mLevelWalls;
}

void cWallCutawayManager::RestoreCutWalls(int32_t level)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t maxLevel = world->GetMaxLevel();
    for (int32_t l = world->GetMinLevel(); l <= maxLevel; ++l) mWallManager->SetLevelRaised(l, true);
    for (WallSegment segment : mCutWalls) {
        WallSegment reversed = Reversed(segment);
        mWallManager->UpdateObjectsOnWall(&segment, true);
        mWallManager->UpdateObjectsOnWall(&reversed, true);
    }
    mCutVertices.clear();
    mCutWalls.clear();
    CollectLevelWalls(level);
}

void cWallCutawayManager::TrackSelectedSim()
{
    if (mUseRequestedPoints) return;
    // Narrowed: TSGlobals() and the object table exist (the original uses them unchecked at 0x3ceca3 and 0x3cecac),
    // and a selected person always has a Sim object (GetSimObject() is used unchecked at 0x3cecdb and 0x3ced02).
    cRZAutoRefCount<ifaces::cITSPerson> person(TSGlobals()->GetObjectTable()->GetSelectedPerson());
    if (!person || !person->GetSimObject()->IsAvailable()) return;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> node;
    if (!person->GetSimObject()->FindModelInterface(cILocomotable::kModelClassId,
                                                    nGZSceneGraph::cICompositionTreeNode::kIid, node.AsPPVoid())) {
        return;
    }
    const nGZSceneGraph::cRigidTransform world = node->GetWorldTransform();
    // WithTileValue works on the position's words: x and y kept as float bits, the height turned into a level.
    int32_t words[3];
    std::memcpy(words, world.Translation(), sizeof(words));
    int32_t tileWords[3];
    worldmath::WithTileValue(tileWords, words);
    nTSWorld::WorldPoint tile;
    std::memcpy(&tile, tileWords, sizeof(tile));

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar || tile.level != toolbar->Level()) return;
    mSimMoved = !mSimPositionValid || PlaceChanged(&mSimPosition, &tile);
    mSimPosition = tile;
    mSimPositionValid = true;
}

void cWallCutawayManager::TrackCamera(nGZSceneGraph::cIViewerRefNode *camera)
{
    if (!camera) camera = SceneManager()->GetViewer();
    nGZSceneGraph::cRigidTransform view;
    const nGZSceneGraph::cRigidTransform *const placed = camera->GetView(&view, 0);
    nGZCompGeom::FrameMath frame;
    frame.mFlags = kOffsetFrameFlag;
    std::memcpy(frame.mOffset, placed->Translation(), sizeof(frame.mOffset));
    frame.SetRotation(placed->Rotation());

    const bool same = mCameraFrameValid && nGZCompGeom::NearlyEqual(mCameraFrame.mOffset[0], frame.mOffset[0]) &&
                      nGZCompGeom::NearlyEqual(mCameraFrame.mOffset[1], frame.mOffset[1]) &&
                      nGZCompGeom::NearlyEqual(mCameraFrame.mOffset[2], frame.mOffset[2]) &&
                      MatricesNearlyEqual(mCameraFrame.mMatrix, frame.mMatrix);
    mCameraMoved = !same;
    mCameraFrameValid = true;
    mCameraFrame = frame;
}

void cWallCutawayManager::CutAroundPosition(bool hasPosition, nGZCompGeom::Vec3 position,
                                            nGZSceneGraph::cIViewerRefNode *camera)
{
    float eye[3];
    EyePosition(eye, camera);
    for (const WallSegment &segment : mCandidateWalls) {
        const WallSegment reversed = Reversed(segment);
        const uint16_t front = worldstructure::RoomBehindWall(&segment.from.x, kRoomKind);
        const uint16_t back = worldstructure::RoomBehindWall(&reversed.from.x, kRoomKind);
        if (front != 0 && back != 0) {
            mCutWalls.insert(segment);
        } else if (front == 0 && back != 0) {
            if (SideOfEye(segment, eye, segment.to, segment.from) < 0.0f) mCutWalls.insert(segment);
        } else if (front != 0 && back == 0) {
            if (SideOfEye(segment, eye, segment.from, segment.to) < 0.0f) mCutWalls.insert(segment);
        }
    }
    mCandidateWalls.clear();
    if (!hasPosition) return;

    nTSWorld::cIWallGraph *const graph = worldsvc::CachedWorldDB()->GetPartitions()->GraphForKind(kWallGraphKind);
    nTSWorld::LightSet lights;
    lights.insert(nTSWorld::LightPoint{position.x, position.y, position.z});
    WallSegmentSet visible;
    graph->VisibleWalls(&lights, eye, mSimPosition.level, &visible);
    if (visible.empty()) return;
    const WallSegmentSet occluding = LevelWallsAmong(visible);
    mOccludingWalls.insert(occluding.begin(), occluding.end());
}

void cWallCutawayManager::CutAroundPoints(const PointList *points)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    float eye[3];
    EyePosition(eye, nullptr);
    for (nTSWorld::WorldPoint point : *points) {
        const uint16_t room = static_cast<uint16_t>(partitions->GetRoomAtPosition(&point.x, kRoomKind, false));
        if (room == 0) {
            if (mCutawayOutside) CutAroundOutdoorPoint(eye, &point, kOutdoorCutRadius);
            continue;
        }
        if (std::find(mRecentRooms.begin(), mRecentRooms.end(), room) != mRecentRooms.end()) continue;
        if (mRecentRooms.size() >= mMemorySize) {
            // ORIGINAL-BUG: with "cutawayMemorySize" 0 and no room remembered the original pops the empty deque
            // (size 0 - 1 at 0x3cd200) and the push brings the size back to 0: nothing is remembered.
            if (mRecentRooms.empty()) continue;
            mRecentRooms.pop_front();
        }
        mRecentRooms.push_back(room);
    }
    const int32_t count = static_cast<int32_t>(mRecentRooms.size());
    for (int32_t i = 0; i < count; ++i) CutRoom(eye, mRecentRooms[static_cast<size_t>(i)]);
}

void cWallCutawayManager::ApplyCuts()
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    CutVertexSet cut;
    for (const WallSegment &segment : mCutWalls) {
        cut.insert(segment.from);
        cut.insert(segment.to);
    }
    // A cut vertex stays up when one of its walls leads to a vertex that is not cut.
    nTSWorld::cIWallGraph *const graph = partitions->GraphForKind(kWallGraphKind);
    CutVertexSet keep;
    for (const LayerVertex &vertex : cut) {
        nTSWorld::cIWallVertex *const node = graph->FindVertex(&vertex.x);
        if (!node) continue;
        nTSWorld::cIWallEdge *const first = node->FirstEdge();
        nTSWorld::cIWallEdge *edge = first;
        do {
            if (cut.find(VertexAt(edge->DestVertex())) == cut.end()) {
                keep.insert(vertex);
                break;
            }
            edge = edge->OnextC();
        } while (edge != first);
    }
    for (const LayerVertex &vertex : keep) cut.erase(vertex);
    for (const WallSegment &segment : mOccludingWalls) {
        cut.insert(segment.from);
        cut.insert(segment.to);
    }

    CutVertexSet lowered;
    CutVertexSet raised;
    if (mWallsChanged) {
        lowered = cut;
        CutVertexSet all;
        for (const WallSegment &segment : mLevelWalls) {
            all.insert(segment.from);
            all.insert(segment.to);
        }
        std::set_difference(all.begin(), all.end(), cut.begin(), cut.end(), std::inserter(raised, raised.end()),
                            nTSWorld::LayerVertexLess());
    } else {
        std::set_difference(cut.begin(), cut.end(), mCutVertices.begin(), mCutVertices.end(),
                            std::inserter(lowered, lowered.end()), nTSWorld::LayerVertexLess());
        std::set_difference(mCutVertices.begin(), mCutVertices.end(), cut.begin(), cut.end(),
                            std::inserter(raised, raised.end()), nTSWorld::LayerVertexLess());
    }
    for (LayerVertex vertex : lowered) mWallManager->SetVertexRaised(&vertex, false);
    for (LayerVertex vertex : raised) mWallManager->SetVertexRaised(&vertex, true);

    // Every wall at a lowered vertex goes down; the objects on it are told when the wall's other end is cut too.
    for (const LayerVertex &vertex : lowered) {
        nTSWorld::cIWallVertex *const node = graph->FindVertex(&vertex.x);
        if (!node) continue;
        nTSWorld::cIWallEdge *const first = node->FirstEdge();
        nTSWorld::cIWallEdge *edge = first;
        do {
            const LayerVertex other = VertexAt(edge->DestVertex());
            WallSegment segment{vertex, other};
            mWallManager->SetSegmentRaised(&segment, false);
            if (cut.find(other) != cut.end()) {
                WallSegment reversed = Reversed(segment);
                mWallManager->UpdateObjectsOnWall(&segment, false);
                mWallManager->UpdateObjectsOnWall(&reversed, false);
            }
            edge = edge->OnextC();
        } while (edge != first);
    }
    // Every wall at a raised vertex goes up unless its other end is still cut; the objects on it are told either way.
    for (const LayerVertex &vertex : raised) {
        nTSWorld::cIWallVertex *const node = graph->FindVertex(&vertex.x);
        if (!node) continue;
        nTSWorld::cIWallEdge *const first = node->FirstEdge();
        nTSWorld::cIWallEdge *edge = first;
        do {
            const LayerVertex other = VertexAt(edge->DestVertex());
            WallSegment segment{vertex, other};
            if (cut.find(other) == cut.end()) mWallManager->SetSegmentRaised(&segment, true);
            WallSegment reversed = Reversed(segment);
            mWallManager->UpdateObjectsOnWall(&segment, true);
            mWallManager->UpdateObjectsOnWall(&reversed, true);
            edge = edge->OnextC();
        } while (edge != first);
    }

    mCutVertices = cut;
    mCutWalls.clear();
    mOccludingWalls.clear();
}

bool __stdcall cWallCutawayManager::PlaceChanged(const nTSWorld::WorldPoint *from, const nTSWorld::WorldPoint *to)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    const int16_t room = partitions->GetRoomAtPosition(&from->x, kRoomKind, true);
    if (room == 0) {
        worldmath::TileQuadrant a;
        worldmath::TileQuadrant b;
        worldmath::PositionToTileQuadrant(&a, &from->x);
        worldmath::PositionToTileQuadrant(&b, &to->x);
        return a.x != b.x || a.y != b.y || a.level != b.level || a.quadrant != b.quadrant;
    }
    return room != partitions->GetRoomAtPosition(&to->x, kRoomKind, true);
}

void cWallCutawayManager::CutRoom(const float *eye, const uint16_t &room)
{
    WallSegmentSet facing;
    for (auto it = mCandidateWalls.begin(); it != mCandidateWalls.end();) {
        const WallSegment segment = *it;
        const auto current = it++;
        const WallSegment reversed = Reversed(segment);
        const uint16_t front = worldstructure::RoomBehindWall(&segment.from.x, kRoomKind);
        const uint16_t back = worldstructure::RoomBehindWall(&reversed.from.x, kRoomKind);
        if (back == room && front == room) {
            mCandidateWalls.erase(current);
            mCutWalls.insert(segment);
            continue;
        }
        float side;
        if (back == room) {
            side = SideOfEye(segment, eye, segment.from, segment.to);
        } else if (front == room) {
            side = SideOfEye(segment, eye, segment.to, segment.from);
        } else {
            continue;
        }
        if (0.0f < side) {
            facing.insert(segment);
            mCandidateWalls.erase(current);
            mCutWalls.insert(segment);
        }
    }

    nTSWorld::LightSet lights;
    for (const WallSegment &segment : facing) {
        lights.insert(GroundPoint(segment.from));
        lights.insert(GroundPoint(segment.to));
    }
    if (!lights.empty()) CutVisibleWalls(&lights, eye, facing.begin()->from.level);
}

void cWallCutawayManager::CutAroundOutdoorPoint(const float *eye, const nTSWorld::WorldPoint *point, float radius)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    float target[3];
    worldmath::WithGroundHeight(target, &point->x);
    const float toTarget[3] = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
    const float distance = Length(toTarget);
    const float inverse = 1.0f / distance;
    const float direction[3] = {toTarget[0] * inverse, toTarget[1] * inverse, toTarget[2] * inverse};

    // The tiles within `radius` of the point's tile, on its level, clamped to the world.
    worlditer::TileCoord centre;
    worldmath::RoundPositionToTile(&centre.x, &point->x);
    // The original rounds up inline; that differs from ceil only for fractions below ~2^-25, and the sole caller
    // passes 2.0f.
    const int32_t reach = static_cast<int32_t>(std::ceil(radius));
    worlditer::TileCoord lo{centre.x - reach, centre.y - reach, centre.level};
    worlditer::TileCoord hi{centre.x + reach, centre.y + reach, centre.level};
    ClampTileBoxToWorld(&lo);
    ClampTileBoxToWorld(&hi);

    nTSWorld::LightSet lights;
    worlditer::TileBoxIterator box;
    for (box.Construct(&lo, &hi); !box.Done(); box.Next()) {
        worlditer::TileEdgeIterator around;
        box.Get(&around.tile);
        if (CornerTouchesRoom(partitions, &around)) continue;
        float corner[3];
        worldmath::TileToFloats(corner, &around.tile.x);
        float ground[3];
        worldmath::WithGroundHeight(ground, corner);
        const float fromTarget[3] = {ground[0] - target[0], ground[1] - target[1], ground[2] - target[2]};
        if (!(Length(fromTarget) <= radius)) continue;
        // Not past the point as seen from the eye.
        const float fromEye[3] = {ground[0] - eye[0], ground[1] - eye[1], ground[2] - eye[2]};
        if (static_cast<float>(nGZCompGeom::Dot87(fromEye, direction)) <= distance) {
            lights.insert(nTSWorld::LightPoint{ground[0], ground[1], ground[2]});
        }
    }
    if (!lights.empty()) CutVisibleWalls(&lights, eye, point->level);
}

void cWallCutawayManager::CutVisibleWalls(const nTSWorld::LightSet *lights, const float *eye, int32_t level)
{
    nTSWorld::cIWallGraph *const graph = worldsvc::CachedWorldDB()->GetPartitions()->GraphForKind(kWallGraphKind);
    WallSegmentSet visible;
    graph->VisibleWalls(lights, eye, level, &visible);
    if (visible.empty()) return;
    const WallSegmentSet seen = LevelWallsAmong(visible);
    mCutWalls.insert(seen.begin(), seen.end());
    WallSegmentSet remaining;
    std::set_difference(mCandidateWalls.begin(), mCandidateWalls.end(), seen.begin(), seen.end(),
                        std::inserter(remaining, remaining.end()), nTSWorld::WallSegmentLess());
    mCandidateWalls = remaining;
}

cWallCutawayManager::WallSegmentSet cWallCutawayManager::LevelWallsAmong(const WallSegmentSet &walls) const
{
    WallSegmentSet found;
    for (const WallSegment &segment : walls) {
        if (mLevelWalls.find(segment) != mLevelWalls.end()) {
            found.insert(segment);
        } else {
            const WallSegment reversed = Reversed(segment);
            if (mLevelWalls.find(reversed) != mLevelWalls.end()) found.insert(reversed);
        }
    }
    return found;
}

} // namespace nTSSG
