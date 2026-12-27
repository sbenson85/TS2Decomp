// nTSSG::cFenceManager (lanes 261211r + 261211t, world-lot WL-F2): see the header.
#include "sg/cFenceManager.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSWeatherInfo.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // FillGeometryContainer, FindLinkedElementPosition, ResetShapesInTree, SetFlagInTree
#include "sg/SgSystemService.h" // GetCachedSceneManager, GetCachedStateService
#include "sg/cExplicitShearBoundNode.h"
#include "sg/cFloorManager.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedIterator.h"
#include "sg/cLightingManager.h" // SkySampleKey
#include "sg/cSceneManager.h"
#include "sg/cShader.h" // ShaderHashMix, ShaderHashCombine
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <bit>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include <set>
#include <string>
#include <string_view>

namespace nTSSG {

static_assert(sizeof(cFenceManager) == cFenceManager::kSize, "cFenceManager size");
static_assert(sizeof(cFenceManager::Level) == 0xd8, "cFenceManager::Level size");
static_assert(offsetof(cFenceManager::Level, mFenceRef) == 0x00, "Level::mFenceRef");
static_assert(offsetof(cFenceManager::Level, mFences) == 0x04, "Level::mFences");
static_assert(offsetof(cFenceManager::Level, mGeometry) == 0x38, "Level::mGeometry");
static_assert(offsetof(cFenceManager::Level, mShapes) == 0x6c, "Level::mShapes");
static_assert(offsetof(cFenceManager::Level, mHalfWallRef) == 0xa0, "Level::mHalfWallRef");
static_assert(offsetof(cFenceManager::Level, mNeedRebuild) == 0xa4, "Level::mNeedRebuild");
static_assert(offsetof(cFenceManager::Level, mNeedVertices) == 0xb1, "Level::mNeedVertices");
static_assert(offsetof(cFenceManager::Level, mNeedIndices) == 0xbe, "Level::mNeedIndices");
static_assert(offsetof(cFenceManager::Level, mIndicesUpdated) == 0xcb, "Level::mIndicesUpdated");

static_assert(offsetof(cFenceManager, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cFenceManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cFenceManager, mLoaded) == 0x14, "mLoaded");
static_assert(offsetof(cFenceManager, mMinLevel) == 0x18, "mMinLevel");
static_assert(offsetof(cFenceManager, mLevels) == 0x1c, "mLevels");
static_assert(offsetof(cFenceManager, mPendingMaterials) == 0x30, "mPendingMaterials");
static_assert(offsetof(cFenceManager, mLevelNodes) == 0x3c, "mLevelNodes");
static_assert(offsetof(cFenceManager, mPostHeights) == 0x50, "mPostHeights");
static_assert(offsetof(cFenceManager, mPendingSegments) == 0x58, "mPendingSegments");
static_assert(offsetof(cFenceManager, mPendingPosts) == 0x60, "mPendingPosts");
static_assert(offsetof(cFenceManager, mExtensions) == 0x68, "mExtensions");
static_assert(offsetof(cFenceManager, mSectorSize) == 0x70, "mSectorSize");
static_assert(offsetof(cFenceManager, mWeatherLit) == 0x74, "mWeatherLit");

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallGraph;
using nTSWorld::cIWallVertex;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::LayerVertexList;
using worldstructure::WallSegment;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kPropertyManagerService = 0x0ac1887e;
constexpr uint32_t kPropertyNotifierIid = 0x6bb22f38;
constexpr uint32_t kCompositionNodeClass = 0xfc700d40;
constexpr uint32_t kCompositionNodeIid = 0x4512dd13;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kFenceGeometryNodeClass = 0xcc2a8ea9;
constexpr uint32_t kCompGeomShapeIid = 0xfcfe5320;
constexpr uint32_t kPositionElementUsage = 0x5b830781;
constexpr uint32_t kFencePostDataIid = 0x4b4bcfd9;
constexpr uint32_t kFenceNodeFlag = 0x17;
constexpr uint16_t kFenceShapeFlags = 0x82;
constexpr float kDeckFoundationHeightOffset = 0.75f;

constexpr const char *kLayerWallImposter = "WallImposter";
constexpr const char *kLayerProps = "Props";
constexpr const char *kLayerShadowMap = "ShadowMap";
constexpr const char *kWeatherLightGroup = "WeatherLight";
constexpr const char *kToggleWallsToken = "togglewalls";
constexpr const char *kWallsUpSuffix = "wallsup";
constexpr const char *kWallsDownSuffix = "wallsdown";

// Product interfaces matching cTSProductFence, cTSProductFenceArch, and cTSProductHalfWall virtual-base order so
// CacheCatalogFenceHeights (0x309f00) reaches cIWallPartEntry (vbtable[4]) and cIFenceFace (vbtable[6] on half walls).
class cIFenceProduct : public cIFenceFace,
                       public virtual cIGZUnknown,
                       public virtual cIProductMaterial,
                       public virtual cIProductIdentity<uint32_t>,
                       public virtual cIWallPartEntry {};

class cIFenceArchProduct : public cIFenceArchFace,
                           public virtual cIGZUnknown,
                           public virtual cIProductMaterial,
                           public virtual cIProductIdentity<uint32_t>,
                           public virtual cIWallPartEntry {};

class cIWallProductFace {
public:
    virtual void UnidentifiedWallSlot0() = 0;
};

class cIHalfWallProduct : public virtual cIGZUnknown,
                          public virtual cIProductMaterial,
                          public virtual cIProductIdentity<uint32_t>,
                          public virtual cIWallPartEntry,
                          public virtual cIWallProductFace,
                          public virtual cIFenceFace {
public:
    virtual void UnidentifiedHalfWallSlot0() = 0;
};

bool ContainsIgnoreCase(std::string_view haystack, std::string_view needle)
{
    if (needle.empty()) {
        return true;
    }
    if (haystack.size() < needle.size()) {
        return false;
    }
    const size_t limit = haystack.size() - needle.size();
    for (size_t i = 0; i <= limit; ++i) {
        size_t j = 0;
        while (j < needle.size() &&
               std::tolower(static_cast<unsigned char>(haystack[i + j])) ==
                   std::tolower(static_cast<unsigned char>(needle[j]))) {
            ++j;
        }
        if (j == needle.size()) {
            return true;
        }
    }
    return false;
}

bool EndsWithIgnoreCase(std::string_view text, std::string_view suffix)
{
    if (text.size() < suffix.size()) {
        return false;
    }
    const size_t offset = text.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(text[offset + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

void SubsetSamplePoint(uint32_t kind, const float (&p0)[3], const float (&p1)[3], float &sampleX, float &sampleY)
{
    if (kind == 0x1000u) {
        sampleX = p0[0];
        sampleY = p0[1];
    } else if (kind == 0x10000u) {
        sampleX = p1[0];
        sampleY = p1[1];
    } else if (kind == 1u || kind == 0x100u) {
        sampleX = (p0[0] + p1[0]) * 0.5f;
        sampleY = (p0[1] + p1[1]) * 0.5f;
    }
}

constexpr uint32_t kMsgRoomChanged = 0x2b4d18fb;
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;
constexpr uint32_t kMsgWallRemoved = 0x2b4cf319;
constexpr uint32_t kMsgWallRemoving = 0xeb4d16d5;
constexpr uint32_t kMsgFloorElevation = 0xab4cf0b5;
constexpr uint32_t kMsgPostAdded = 0x8b4e14b8;
constexpr uint32_t kMsgPostRemoved = 0x8b4e14c0;
constexpr uint32_t kMsgPostChanged = 0x0b537176;
constexpr uint32_t kMsgViewChanged = 0xcb46c21d;
constexpr uint32_t kMsgWeatherA = 0x522ced95;
constexpr uint32_t kMsgWeatherB = 0xb23b7d6f;
constexpr uint32_t kMsgWeatherC = 0x8b;
constexpr uint32_t kMsgWeatherD = 0x323a2b18;
constexpr uint32_t kMsgSectorSize = 0xcc350cdd;

constexpr const char *kSectorSizeKey = "fenceSectorSize";
constexpr const char *kFenceHighlightGroup = "FenceHighlight";
constexpr int32_t kAllLevelsSentinel = -786; // 0xfffffcee passed by Update -> UpdateChanged

// Layout of nTSWorld::cFencePostAddSpec (iid 0x4b4bcfd9) as read by DoMessage (0x306820).
struct FencePostMessageData : nTSWorld::cWorldDBMessageData {
    uint32_t mId;      // +0x08
    LayerVertex mPost; // +0x0c
};
static_assert(offsetof(FencePostMessageData, mId) == 0x08 && offsetof(FencePostMessageData, mPost) == 0x0c,
              "FencePostMessageData layout");

cIWorldDB *World() { return worldsvc::CachedWorldDB(); }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cISceneManager *Scene() { return static_cast<cISceneManager *>(GetCachedSceneManager()); }

WallSegment AsWallSegment(const FloorEdge &edge)
{
    WallSegment seg{};
    seg.from = {edge.point[0].x, edge.point[0].y, edge.point[0].level};
    seg.to = {edge.point[1].x, edge.point[1].y, edge.point[1].level};
    return seg;
}

void EdgeToRect(const FloorEdge &edge, float (&out)[6])
{
    static_assert(sizeof(FloorEdge) == sizeof(out), "FloorEdge is 6 words");
    std::memcpy(out, &edge, sizeof(out));
}

FloorEdge FromWallSegment(const WallSegment &seg)
{
    FloorEdge edge{};
    edge.point[0] = {seg.from.x, seg.from.y, seg.from.level};
    edge.point[1] = {seg.to.x, seg.to.y, seg.to.level};
    return edge;
}

LayerVertex AsLayerVertex(const worlditer::PointCoord &pt)
{
    return LayerVertex{pt.x, pt.y, pt.level};
}

int32_t SegmentBucket(const FloorEdge *segment, const uint32_t *wallId)
{
    int32_t bucket = static_cast<int32_t>(cFenceManager::BucketForSegment(segment, cFenceManager::kSegmentBuckets));
    if (worldcatalog::IsKind3(wallId)) {
        bucket += cFenceManager::kHalfWallOffset;
    }
    return bucket;
}

} // namespace

uint32_t __cdecl FenceManagerClassId() { return cFenceManager::kClassId; }

cFenceManager *__cdecl cFenceManager::Create() { return new cFenceManager(); }

cFenceManager *__fastcall cFenceManagerAdapters::Construct(void *memory, void *)
{
    return new (memory) cFenceManager();
}

cFenceManager::cFenceManager()
{
    mMessageIds.insert(kMsgRoomChanged);
    mMessageIds.insert(kMsgWallAdded);
    mMessageIds.insert(kMsgWallRemoved);
    mMessageIds.insert(kMsgWallRemoving);
    mMessageIds.insert(kMsgFloorElevation);
    mMessageIds.insert(kMsgPostAdded);
    mMessageIds.insert(kMsgPostRemoved);
    mMessageIds.insert(kMsgPostChanged);
    mMessageIds.insert(kMsgViewChanged);
    mMessageIds.insert(kMsgWeatherA);
    mMessageIds.insert(kMsgWeatherB);
    mMessageIds.insert(kMsgWeatherC);
    mMessageIds.insert(kMsgWeatherD);
}

cFenceManager::~cFenceManager() noexcept = default;

bool cFenceManager::QueryInterface(uint32_t iid, void **out)
{
    if (out != nullptr && (iid == kUnknownIid || iid == cIFenceManager::kIid)) {
        *out = static_cast<cIFenceManager *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cFenceManager::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) {
        delete this;
        return 0;
    }
    return count;
}

bool cFenceManager::Init()
{
    cIGZMessageTarget2 *target = static_cast<cIGZMessageTarget2 *>(this);
    mMessageIds.AddNotifications(target, nullptr);

    cRZAutoRefCount<cIGZPropertyManagerString> propMgr;
    if (cIGZFrameWork *fw = RZFramework()) {
        fw->GetSystemService(kPropertyManagerService, kPropertyNotifierIid, propMgr.AsPPVoid());
    }
    const GZServiceString key(kSectorSizeKey);
    gz::AnyUint32 defaultSize(2);
    propMgr->AddNotification(target, kMsgSectorSize, &key, &defaultSize);
    return true;
}

bool cFenceManager::Shutdown()
{
    cIGZMessageTarget2 *target = static_cast<cIGZMessageTarget2 *>(this);
    mMessageIds.RemoveNotifications(target, nullptr);

    cRZAutoRefCount<cIGZPropertyManagerString> propMgr;
    if (cIGZFrameWork *fw = RZFramework()) {
        fw->GetSystemService(kPropertyManagerService, kPropertyNotifierIid, propMgr.AsPPVoid());
    }
    const GZServiceString key(kSectorSizeKey);
    propMgr->RemoveNotification(target, kMsgSectorSize, &key);
    mLevelNodes.clear();
    return true;
}

void cFenceManager::Clear()
{
    cISceneManager *scene = Scene();
    const int32_t firstFrame = scene->FirstFrame();
    const int32_t count = static_cast<int32_t>(mLevelNodes.size());
    for (int32_t i = 0; i < count; ++i) {
        scene->RemoveNodeFromFrame(mLevelNodes[i].Get(), firstFrame + i);
    }
    mLevelNodes.clear();
    mPendingSegments.clear();
    mPendingPosts.clear();
    mPendingMaterials.clear();
    mPostHeights.clear();
    mLevels.clear();
    mLoaded = false;
}

bool cFenceManager::AddSegment(const FloorEdge *segment, const uint32_t *wallId, bool now)
{
    cIWorldDB *world = World();
    worldmath::TileQuadrant left{};
    worldmath::TileQuadrant right{};
    float rect[6];
    EdgeToRect(*segment, rect);
    worldrect::SegmentToQuadrants(&left, rect);
    worldrect::ReversedSegmentToQuadrants(&right, rect);
    const nTSWorld::WorldTile leftTile{left.x, left.y, left.level, 0};
    const nTSWorld::WorldTile rightTile{right.x, right.y, right.level, 0};
    cIPartitionManager *partitions = world->GetPartitions();
    const WallSegment ws = AsWallSegment(*segment);
    if (!partitions->HasWallSegment(&ws)) {
        return false;
    }
    if (!world->IsInside(&leftTile) && !world->IsInside(&rightTile)) {
        return false;
    }
    if (!worldcatalog::IsKind1Or3(wallId)) {
        return false;
    }
    QueueSegment(wallId, segment, now);
    CreateExtension(wallId, segment);
    return true;
}

bool cFenceManager::RemoveSegment(const FloorEdge *segment, bool now)
{
    cIWorldDB *world = World();
    cIPartitionManager *partitions = world->GetPartitions();
    const WallSegment ws = AsWallSegment(*segment);
    uint32_t wallId = partitions->GetWallId(&ws);
    if (!worldcatalog::IsKind1Or3(&wallId)) {
        return false;
    }
    const FloorEdge wallSeg = FromWallSegment(partitions->WallSegmentOf(&ws));
    const int32_t levelIdx = wallSeg.point[0].level - world->GetMinLevel();
    const int32_t bucket = SegmentBucket(&wallSeg, &wallId);
    mLevels[levelIdx].mFences[bucket]->RemoveSegment(segment, now);
    mLevels[levelIdx].mNeedRebuild[bucket] = true;
    RemoveExtension(&wallSeg, wallId);
    return true;
}

bool cFenceManager::RestoreFenceSegment(const FloorEdge *segment, const uint32_t *wallId)
{
    FloorEdge ordered{};
    cFloorThicknessGeometryNode::OrderEdge(&ordered, segment);
    auto it = mPendingSegments.find(ordered);
    if (it != mPendingSegments.end()) {
        if (it->second.mRemove) {
            mPendingSegments.erase(it);
        }
        return false;
    }
    mPendingSegments.emplace(ordered, PendingFenceOp{*wallId, false});
    return true;
}

void cFenceManager::RemoveFenceSegment(const FloorEdge *segment)
{
    FloorEdge ordered{};
    cFloorThicknessGeometryNode::OrderEdge(&ordered, segment);
    auto it = mPendingSegments.find(ordered);
    if (it != mPendingSegments.end()) {
        if (!it->second.mRemove) {
            mPendingSegments.erase(it);
        }
        return;
    }
    mPendingSegments.emplace(ordered, PendingFenceOp{0, true});
}

bool cFenceManager::RestoreFencePost(const LayerVertex *post, const uint32_t *postId)
{
    auto it = mPendingPosts.find(*post);
    if (it != mPendingPosts.end()) {
        if (it->second.mRemove) {
            mPendingPosts.erase(it);
        }
        return false;
    }
    mPendingPosts.emplace(*post, PendingFenceOp{*postId, false});
    return true;
}

void cFenceManager::RemoveFencePost(const LayerVertex *post)
{
    auto it = mPendingPosts.find(*post);
    if (it != mPendingPosts.end()) {
        if (!it->second.mRemove) {
            mPendingPosts.erase(it);
        }
        return;
    }
    mPendingPosts.emplace(*post, PendingFenceOp{0, true});
}

void cFenceManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t oldEnd = oldMin + static_cast<int32_t>(mLevelNodes.size());
    const int32_t oldMax = oldEnd - 1;
    if (oldMax == maxLevel && oldMin == minLevel) {
        return;
    }

    mMinLevel = minLevel;
    const int32_t diffMin = minLevel - oldMin;
    const int32_t diffMax = maxLevel - oldMax;

    if (oldMin < oldEnd && oldMin <= maxLevel && minLevel <= oldMax) {
        if (diffMin < 0) {
            const int32_t addBelow = -diffMin;
            for (int32_t i = 0; i < addBelow; ++i) {
                mLevels.emplace_front();
            }
            for (int32_t i = 0; i < addBelow; ++i) {
                AddLevel(false, oldMin - 1 - i);
            }
        } else if (diffMin > 0) {
            for (int32_t i = 0; i < diffMin; ++i) {
                RemoveLevel(false);
            }
        }

        if (diffMax > 0) {
            for (int32_t i = 0; i < diffMax; ++i) {
                mLevels.emplace_back();
            }
            for (int32_t i = 0; i < diffMax; ++i) {
                AddLevel(true, oldEnd + i);
            }
        } else if (diffMax < 0) {
            const int32_t removeAbove = -diffMax;
            for (int32_t i = 0; i < removeAbove; ++i) {
                RemoveLevel(true);
            }
        }
    } else {
        mLevels.clear();
        mLevelNodes.clear();
        const int32_t count = maxLevel - minLevel + 1;
        if (count > 0) {
            mLevels.resize(static_cast<size_t>(count));
        }
        for (int32_t i = 0; i < count; ++i) {
            AddLevel(true, minLevel + i);
        }
    }
}

void cFenceManager::Load(int32_t /*width*/, int32_t /*height*/)
{
    cIWorldDB *world = World();
    const int32_t levelCount = world->GetLevelCount();
    mMinLevel = world->GetMinLevel();
    mPostHeights.clear();
    mLevels.clear();
    if (levelCount > 0) {
        mLevels.resize(static_cast<size_t>(levelCount));
    }
    ClearLevelNodeChildren();
    ResetLevelNodes();
}

void cFenceManager::RebuildAll()
{
    cIWorldDB *world = World();
    cIPartitionManager *partitions = world->GetPartitions();

    for (int32_t level = world->GetMinLevel(); level <= world->GetMaxLevel(); ++level) {
        CreateLevelGeometry(level);
    }
    CacheCatalogFenceHeights();

    const int32_t segCount = static_cast<int32_t>(partitions->SegmentCount());
    std::set<FloorEdge, FloorEdgeLess, GZServiceAllocator<FloorEdge>> invalidWalls;
    for (int32_t i = 0; i < segCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetSegment(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->GetWallId(&ws);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            AddSegment(&seg, &wallId, false);
        } else if (worldcatalog::Kind(&wallId) == -1) {
            invalidWalls.insert(seg);
        }
    }
    for (const FloorEdge &seg : invalidWalls) {
        const WallSegment ws = AsWallSegment(seg);
        partitions->RemoveWall(&ws);
    }

    const int32_t unnamedCount = static_cast<int32_t>(partitions->UnnamedWallCount());
    for (int32_t i = 0; i < unnamedCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetUnnamedWall(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->UnnamedWallId(&ws);
        if (worldcatalog::IsKind2(&wallId)) {
            AddSecondSegment(&wallId, &seg);
        }
    }

    LayerVertexList posts;
    if (partitions->PrunePosts(&posts)) {
        for (const LayerVertex &post : posts) {
            if (partitions->HasPost(&post) && !HasNonFenceWallAtPost(&post)) {
                uint32_t postId = partitions->GetPostId(&post);
                const int32_t levelIdx = post.level - world->GetMinLevel();
                const bool isKind3 = worldcatalog::IsKind3(&postId);
                if (worldcatalog::Kind(&postId) == -1) {
                    partitions->RemovePostAs(&post, postId);
                } else {
                    const int32_t bucket = isKind3 ? kHalfWallPostBucket : kRegularPostBucket;
                    mLevels[levelIdx].mFences[bucket]->BuildPost(&postId, &post, false);
                }
            }
        }
    }

    for (int32_t level = world->GetMinLevel(); level <= world->GetMaxLevel(); ++level) {
        const int32_t levelIdx = level - world->GetMinLevel();
        for (int32_t b = 0; b < kBucketCount; ++b) {
            mLevels[levelIdx].mGeometry[b]->Rebuild();
        }
    }

    BindAllMaterials();
    mLoaded = true;
    for (const auto &node : mLevelNodes) {
        nGZSceneGraph::ResetShapesInTree(node.Get());
    }
}

void cFenceManager::ResetLevelNodes()
{
    cISceneManager *scene = Scene();
    const int32_t lastFrame = scene->LastFrame();
    const int32_t firstFrame = scene->FirstFrame();
    const int32_t oldCount = static_cast<int32_t>(mLevelNodes.size());
    for (int32_t i = 0; i < oldCount; ++i) {
        const int32_t frame = firstFrame + i;
        if (frame <= lastFrame) {
            scene->RemoveNodeFromFrame(mLevelNodes[i].Get(), frame);
        }
    }
    mLevelNodes.clear();

    for (int32_t frame = firstFrame; frame <= lastFrame; ++frame) {
        cRZAutoRefCount<cICompositionTreeNode> node;
        GZCOM()->GetClassObject(kCompositionNodeClass, kCompositionNodeIid, node.AsPPVoid());
        scene->AddNodeToFrame(node.Get(), frame);
        mLevelNodes.push_back(node);
    }
}

void cFenceManager::UpdateChanged(int32_t /*level*/, bool bindMaterials)
{
    cIWorldDB *world = World();
    const int32_t activeLevel = Toolbar()->Level();
    bool activeTouched = false;

    for (int32_t level = world->GetMinLevel(); level <= world->GetMaxLevel(); ++level) {
        const int32_t levelIdx = level - world->GetMinLevel();
        for (int32_t b = 0; b < kBucketCount; ++b) {
            Level &lvl = mLevels[levelIdx];
            if (lvl.mNeedRebuild[b]) {
                lvl.mGeometry[b]->Rebuild();
                lvl.mNeedRebuild[b] = false;
                lvl.mIndicesUpdated[b] = false;
                if (level == activeLevel) {
                    activeTouched = true;
                }
            } else if (lvl.mNeedVertices[b]) {
                lvl.mFences[b]->UpdateChangedVertices();
                if (level == activeLevel) {
                    activeTouched = true;
                }
            } else if (lvl.mNeedIndices[b]) {
                lvl.mFences[b]->UpdateChangedIndices();
                lvl.mIndicesUpdated[b] = true;
            } else if (lvl.mIndicesUpdated[b]) {
                lvl.mFences[b]->ClearChanged();
                lvl.mIndicesUpdated[b] = false;
            }
            lvl.mNeedVertices[b] = false;
            lvl.mNeedIndices[b] = false;
        }
    }

    if (bindMaterials) {
        for (const PendingFenceMaterial &entry : mPendingMaterials) {
            BindSegmentMaterials(&entry.mSegment, &entry.mWallId);
        }
    }
    mPendingMaterials.clear();

    if (activeTouched) {
        if (Toolbar()->View() == 0) {
            UpdateLevelCutaway(Toolbar()->Level(), false);
        }
    }
}

void cFenceManager::Update()
{
    if (mLoaded) {
        FlushPending();
        UpdateChanged(kAllLevelsSentinel, true);
    }
}

bool cFenceManager::HasPost(const LayerVertex *post)
{
    const int32_t minLevel = World()->GetMinLevel();
    const uint32_t idx = static_cast<uint32_t>(post->level - minLevel);
    if (idx < mLevels.size()) {
        if (cIFenceGeometryNode *node = mLevels[idx].mFences[kRegularPostBucket].Get()) {
            return node->HasPost(post);
        }
    }
    return false;
}

bool cFenceManager::HighlightSegment(const FloorEdge *segment, bool highlight)
{
    cIWorldDB *world = World();
    cIPartitionManager *partitions = world->GetPartitions();
    const WallSegment ws = AsWallSegment(*segment);
    uint32_t wallId = partitions->GetWallId(&ws);
    if (!worldcatalog::IsKind1Or3(&wallId)) {
        return false;
    }

    const int32_t levelIdx = segment->point[0].level - world->GetMinLevel();
    Level &lvl = mLevels[levelIdx];
    const int32_t bucket = SegmentBucket(segment, &wallId);
    cRZAutoRefCount<nGZSceneGraph::cIShape> shape = lvl.mShapes[bucket];
    GeometrySubsetNames subsets;
    if (!lvl.mFences[bucket]->ListSubsetNames(segment, &wallId, &subsets)) {
        return false;
    }
    for (const GeometrySubsetName &entry : subsets) {
        const char *name = entry.mName.c_str();
        if (highlight) {
            shape->AddRenderGroup(kFenceHighlightGroup, name);
        } else {
            shape->RemoveRenderGroup(kFenceHighlightGroup, name);
        }
        lvl.mFences[bucket]->MarkChanged(name);
    }
    return true;
}

cICompositionTreeNode *cFenceManager::GetLevelNode(int32_t level)
{
    cISceneManager *scene = Scene();
    const int32_t firstFrame = scene->FirstFrame();
    (void)scene->LastFrame(); // mirrors original call (result discarded)
    return mLevelNodes[static_cast<size_t>(level - firstFrame)].Get();
}

float cFenceManager::GetPostHeight(const LayerVertex *post)
{
    auto it = mPostHeights.find(*post);
    if (it != mPostHeights.end()) {
        return it->second.mHeight;
    }
    return 0.0f;
}

bool cFenceManager::DoMessage(void *message)
{
    if (message == nullptr) {
        return false;
    }
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMessage2StandardIid, msg.AsPPVoid())) {
        return false;
    }

    const uint32_t type = msg->GetType();
    switch (type) {
    case kMsgPostAdded: {
        cRZAutoRefCount<FencePostMessageData> data;
        msg->GetIGZUnknown()->QueryInterface(kFencePostDataIid, data.AsPPVoid());
        uint32_t postId = data->mId;
        const LayerVertex post = data->mPost;
        if (!HasNonFenceWallAtPost(&post)) {
            const int32_t levelIdx = post.level - World()->GetMinLevel();
            const int32_t bucket = worldcatalog::IsKind3(&postId) ? kHalfWallPostBucket : kRegularPostBucket;
            mLevels[levelIdx].mFences[bucket]->BuildPost(&postId, &post, false);
            mLevels[levelIdx].mNeedRebuild[bucket] = true;
        }
        RefreshPostFloor(&post);
        break;
    }
    case kMsgPostRemoved: {
        cRZAutoRefCount<FencePostMessageData> data;
        msg->GetIGZUnknown()->QueryInterface(kFencePostDataIid, data.AsPPVoid());
        uint32_t postId = data->mId;
        const LayerVertex post = data->mPost;
        const int32_t levelIdx = post.level - World()->GetMinLevel();
        const int32_t bucket = worldcatalog::IsKind3(&postId) ? kHalfWallPostBucket : kRegularPostBucket;
        mLevels[levelIdx].mFences[bucket]->UnbuildPost(&post);
        mLevels[levelIdx].mNeedRebuild[bucket] = true;
        RefreshPostFloor(&post);
        break;
    }
    case kMsgPostChanged: {
        cRZAutoRefCount<FencePostMessageData> data;
        msg->GetIGZUnknown()->QueryInterface(kFencePostDataIid, data.AsPPVoid());
        uint32_t postId = data->mId;
        const LayerVertex post = data->mPost;
        const int32_t bucket = worldcatalog::IsKind3(&postId) ? kHalfWallPostBucket : kRegularPostBucket;
        UpdatePost(&post, bucket);
        RefreshPostFloor(&post);
        break;
    }
    case kMsgRoomChanged: {
        const uint16_t room = static_cast<uint16_t>(msg->GetData1());
        cIWorldDB *world = World();
        cIPartitionManager *partitions = world->GetPartitions();
        const int32_t minLevel = world->GetMinLevel();
        const int32_t segCount = static_cast<int32_t>(partitions->SegmentCount());
        for (int32_t i = 0; i < segCount; ++i) {
            const FloorEdge seg = FromWallSegment(partitions->GetSegment(static_cast<uint32_t>(i)));
            worldmath::TileQuadrant left{};
            worldmath::TileQuadrant right{};
            float rect[6];
            EdgeToRect(seg, rect);
            worldrect::SegmentToQuadrants(&left, rect);
            worldrect::ReversedSegmentToQuadrants(&right, rect);
            LayerVertex leftCentre{};
            LayerVertex rightCentre{};
            worldmath::QuadrantCentre(&leftCentre.x, &left);
            worldmath::QuadrantCentre(&rightCentre.x, &right);
            const uint16_t roomA = static_cast<uint16_t>(partitions->GetRoomAtPosition(&leftCentre.x, 0, false));
            const uint16_t roomB = static_cast<uint16_t>(partitions->GetRoomAtPosition(&rightCentre.x, 0, false));
            const WallSegment ws = AsWallSegment(seg);
            if ((roomA == room || roomB == room) && partitions->WallHasRecord(&ws)) {
                uint32_t wallId = partitions->GetWallId(&ws);
                if (worldcatalog::IsKind1Or3(&wallId)) {
                    UpdateSegment(&seg);
                    const LayerVertex ptA = AsLayerVertex(seg.point[0]);
                    const LayerVertex ptB = AsLayerVertex(seg.point[1]);
                    if (static_cast<uint16_t>(partitions->GetRoomAtPosition(&ptA.x, 0, false)) == room) {
                        UpdatePost(&ptA, -1);
                    }
                    if (static_cast<uint16_t>(partitions->GetRoomAtPosition(&ptB.x, 0, false)) == room) {
                        UpdatePost(&ptB, -1);
                    }
                    const bool isKind3 = worldcatalog::IsKind3(&wallId);
                    const int32_t levelIdx = seg.point[0].level - minLevel;
                    mLevels[levelIdx].mNeedRebuild[isKind3 ? kHalfWallPostBucket : kRegularPostBucket] = true;
                    const int32_t bucket = static_cast<int32_t>(BucketForSegment(&seg, kSegmentBuckets)) +
                                           (isKind3 ? kHalfWallOffset : 0);
                    mLevels[levelIdx].mNeedRebuild[bucket] = true;
                }
            }
        }
        break;
    }
    case kMsgWallAdded: {
        cRZAutoRefCount<nTSWorld::cWallAddSpec> spec;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallAddSpec::kIid, spec.AsPPVoid());
        uint32_t wallId = spec->mId;
        const FloorEdge seg = FromWallSegment(spec->mSegment);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            AddSegment(&seg, &wallId, false);
        } else if (worldcatalog::IsKind2(&wallId)) {
            AddSecondSegment(&wallId, &seg);
            mPendingMaterials.push_back(PendingFenceMaterial{seg, wallId});
            const int32_t levelIdx = seg.point[0].level - World()->GetMinLevel();
            mLevels[levelIdx].mNeedRebuild[kSecondKindBucket] = true;
        } else {
            const LayerVertex ptA = AsLayerVertex(seg.point[0]);
            const LayerVertex ptB = AsLayerVertex(seg.point[1]);
            UpdatePost(&ptA, -1);
            UpdatePost(&ptB, -1);
            UpdateChanged(seg.point[0].level, true);
        }
        break;
    }
    case kMsgWallRemoved: {
        cRZAutoRefCount<nTSWorld::cWallRemoveSpec> spec;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallRemoveSpec::kIid, spec.AsPPVoid());
        uint32_t wallId = spec->mId;
        const FloorEdge seg = FromWallSegment(spec->mSegment);
        if (!worldcatalog::IsKind1Or3(&wallId) && !worldcatalog::IsKind2(&wallId)) {
            const LayerVertex ptA = AsLayerVertex(seg.point[0]);
            const LayerVertex ptB = AsLayerVertex(seg.point[1]);
            UpdatePost(&ptA, -1);
            UpdatePost(&ptB, -1);
            UpdateChanged(seg.point[0].level, true);
        }
        break;
    }
    case kMsgWallRemoving: {
        cRZAutoRefCount<nTSWorld::cWallRemoveSpec> spec;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cWallRemoveSpec::kIid, spec.AsPPVoid());
        uint32_t wallId = spec->mId;
        const FloorEdge seg = FromWallSegment(spec->mSegment);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            const int32_t bucket = SegmentBucket(&seg, &wallId);
            const int32_t levelIdx = seg.point[0].level - World()->GetMinLevel();
            mLevels[levelIdx].mNeedRebuild[bucket] = true;
            RemoveSegment(&seg, false);
        } else if (worldcatalog::IsKind2(&wallId)) {
            cIWorldDB *world = World();
            cIPartitionManager *partitions = world->GetPartitions();
            const WallSegment ws = AsWallSegment(seg);
            const FloorEdge unnamed = FromWallSegment(partitions->UnnamedSegment(&ws));
            const int32_t levelIdx = unnamed.point[0].level - world->GetMinLevel();
            mLevels[levelIdx].mFences[kSecondKindBucket]->RemoveSecondSegment(&unnamed);
            const LayerVertex ptA = AsLayerVertex(unnamed.point[0]);
            const LayerVertex ptB = AsLayerVertex(unnamed.point[1]);
            UpdatePairPost(&ptA);
            UpdatePairPost(&ptB);
            mLevels[levelIdx].mNeedRebuild[kSecondKindBucket] = true;
        }
        break;
    }
    case kMsgFloorElevation: {
        cRZAutoRefCount<nTSWorld::cFloorElevationChange> change;
        msg->GetIGZUnknown()->QueryInterface(nTSWorld::cFloorElevationChange::kIid, change.AsPPVoid());
        const int32_t tile[3]{change->mX, change->mY, change->mLevel};
        LayerVertex corner{};
        worldmath::TileToFloats(&corner.x, tile);
        OnElevationChanged(&corner);
        --corner.level;
        OnElevationChanged(&corner);
        break;
    }
    case kMsgViewChanged: {
        const bool show = msg->GetData2() != 0;
        const int32_t level = static_cast<int32_t>(msg->GetData1());
        UpdateLevelCutaway(level, show);
        break;
    }
    case kMsgWeatherA:
    case kMsgWeatherB:
    case kMsgWeatherC:
    case kMsgWeatherD:
        UpdateWeatherLight();
        break;
    case kMsgSectorSize: {
        if (msg->HasData2()) {
            if (const auto *val = static_cast<const gz::AnyUint32 *>(msg->GetVoid2())) {
                mSectorSize = val->mValue;
                if (mLoaded) {
                    cIWorldDB *world = World();
                    const int32_t levelCount = world->GetLevelCount();
                    const int32_t minLevel = world->GetMinLevel();
                    cIPartitionManager *partitions = world->GetPartitions();

                    for (int32_t i = 0; i < levelCount; ++i) {
                        for (int32_t b = 0; b < kBucketCount; ++b) {
                            mLevels[i].mFences[b]->SetDetailLevel(mSectorSize);
                        }
                    }

                    const int32_t segCount = static_cast<int32_t>(partitions->SegmentCount());
                    for (int32_t i = 0; i < segCount; ++i) {
                        const FloorEdge seg = FromWallSegment(partitions->GetSegment(static_cast<uint32_t>(i)));
                        const WallSegment ws = AsWallSegment(seg);
                        uint32_t wallId = partitions->GetWallId(&ws);
                        if (worldcatalog::IsKind1Or3(&wallId)) {
                            RemoveSegment(&seg, false);
                            AddSegment(&seg, &wallId, false);
                        }
                    }

                    const int32_t unnamedCount = static_cast<int32_t>(partitions->UnnamedWallCount());
                    for (int32_t i = 0; i < unnamedCount; ++i) {
                        const FloorEdge seg = FromWallSegment(partitions->GetUnnamedWall(static_cast<uint32_t>(i)));
                        const WallSegment ws = AsWallSegment(seg);
                        uint32_t wallId = partitions->UnnamedWallId(&ws);
                        if (worldcatalog::IsKind2(&wallId)) {
                            const int32_t levelIdx = seg.point[0].level - minLevel;
                            mLevels[levelIdx].mFences[kSecondKindBucket]->RemoveSecondSegment(&seg);
                            AddSecondSegment(&wallId, &seg);
                        }
                    }

                    LayerVertexList posts;
                    if (partitions->PrunePosts(&posts)) {
                        for (const LayerVertex &post : posts) {
                            if (partitions->HasPost(&post) && !HasNonFenceWallAtPost(&post)) {
                                uint32_t postId = partitions->GetPostId(&post);
                                const int32_t levelIdx = post.level - minLevel;
                                const int32_t bucket =
                                    worldcatalog::IsKind3(&postId) ? kHalfWallPostBucket : kRegularPostBucket;
                                mLevels[levelIdx].mFences[bucket]->UnbuildPost(&post);
                                mLevels[levelIdx].mFences[bucket]->BuildPost(&postId, &post, false);
                            }
                        }
                    }

                    for (int32_t i = 0; i < levelCount; ++i) {
                        for (int32_t b = 0; b < kBucketCount; ++b) {
                            mLevels[i].mGeometry[b]->Rebuild();
                        }
                    }
                    BindAllMaterials();
                }
            }
        }
        break;
    }
    default:
        break;
    }
    return true;
}

void cFenceManager::ClearLevelNodeChildren()
{
    for (const auto &node : mLevelNodes) {
        if (cICompositionTreeNode *n = node.Get()) {
            while (n->HasChildren()) {
                n->RemoveChild(n->GetChildren().mCurrent);
            }
        }
    }
}

void cFenceManager::AddLevel(bool back, int32_t level)
{
    cRZAutoRefCount<cICompositionTreeNode> node;
    GZCOM()->GetClassObject(kCompositionNodeClass, kCompositionNodeIid, node.AsPPVoid());
    Scene()->AddNodeToFrame(node.Get(), level);
    if (back) {
        mLevelNodes.push_back(node);
    } else {
        mLevelNodes.push_front(node);
    }
    CreateLevelGeometry(level);
}

void cFenceManager::RemoveLevel(bool back)
{
    if (back) {
        mLevels.pop_back();
        mLevelNodes.pop_back();
    } else {
        mLevels.pop_front();
        mLevelNodes.pop_front();
    }
}

void cFenceManager::QueueSegment(const uint32_t *wallId, const FloorEdge *segment, bool now)
{
    const int32_t levelIdx = segment->point[0].level - World()->GetMinLevel();
    const int32_t bucket = SegmentBucket(segment, wallId);
    const int32_t id = static_cast<int32_t>(*wallId);
    mLevels[levelIdx].mFences[bucket]->AddSegment(segment, &id, now);
    mLevels[levelIdx].mNeedRebuild[bucket] = true;
    mPendingMaterials.push_back(PendingFenceMaterial{*segment, *wallId});
}

void cFenceManager::AddSecondSegment(const uint32_t *wallId, const FloorEdge *segment)
{
    const int32_t levelIdx = segment->point[0].level - World()->GetMinLevel();
    const int32_t id = static_cast<int32_t>(*wallId);
    mLevels[levelIdx].mFences[kSecondKindBucket]->AddSecondSegment(segment, &id);
    mLevels[levelIdx].mNeedRebuild[kSecondKindBucket] = true;
}

uint32_t __cdecl cFenceManager::BucketForSegment(const FloorEdge *segment, uint32_t count)
{
    FloorEdge ordered{};
    cFloorThicknessGeometryNode::OrderEdge(&ordered, segment);
    const uint32_t h1 = nGZSceneGraph::ShaderHashMix(
        static_cast<uint32_t>(static_cast<int32_t>(ordered.point[0].x) + static_cast<int32_t>(ordered.point[0].y)));
    const uint32_t h2 = nGZSceneGraph::ShaderHashMix(
        static_cast<uint32_t>(static_cast<int32_t>(ordered.point[1].x) + static_cast<int32_t>(ordered.point[1].y)));
    return nGZSceneGraph::ShaderHashCombine(h2, h1) % count;
}

void cFenceManager::FlushPending()
{
    cIWorldDB *world = World();
    if (world == nullptr) {
        return;
    }
    cIPartitionManager *partitions = world->GetPartitions();
    if (partitions == nullptr) {
        return;
    }
    const int32_t minLevel = world->GetMinLevel();

    if (!mPendingSegments.empty()) {
        for (const auto &kv : mPendingSegments) {
            const FloorEdge &seg = kv.first;
            const PendingFenceOp &op = kv.second;
            const int32_t levelIdx = seg.point[0].level - minLevel;
            const int32_t bucket = static_cast<int32_t>(BucketForSegment(&seg, kSegmentBuckets));
            cIFenceGeometryNode *node = mLevels[levelIdx].mFences[bucket].Get();
            if (!op.mRemove) {
                node->ShowSegment(&seg, static_cast<int32_t>(op.mId));
                CreateExtension(&op.mId, &seg);
            } else {
                node->HideSegment(&seg);
                RemoveExtension(&seg, 0);
            }
            mLevels[levelIdx].mNeedIndices[bucket] = true;
        }
        mPendingSegments.clear();
    }

    if (!mPendingPosts.empty()) {
        for (const auto &kv : mPendingPosts) {
            const LayerVertex &post = kv.first;
            const PendingFenceOp &op = kv.second;
            const int32_t levelIdx = post.level - minLevel;
            cIFenceGeometryNode *node = mLevels[levelIdx].mFences[kRegularPostBucket].Get();
            if (!op.mRemove) {
                if (partitions->HasPost(&post)) {
                    node->ShowPost(&post, static_cast<int32_t>(op.mId));
                }
            } else {
                node->HidePost(&post);
            }
            mLevels[levelIdx].mNeedIndices[kRegularPostBucket] = true;
        }
        mPendingPosts.clear();
    }
}

void cFenceManager::BindAllMaterials()
{
    cIPartitionManager *partitions = World()->GetPartitions();

    const int32_t segCount = static_cast<int32_t>(partitions->SegmentCount());
    for (int32_t i = 0; i < segCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetSegment(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->GetWallId(&ws);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            BindSegmentMaterials(&seg, &wallId);
        }
    }

    const int32_t unnamedCount = static_cast<int32_t>(partitions->UnnamedWallCount());
    for (int32_t i = 0; i < unnamedCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetUnnamedWall(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->UnnamedWallId(&ws);
        if (worldcatalog::IsKind2(&wallId)) {
            BindSegmentMaterials(&seg, &wallId);
        }
    }
}

bool __cdecl cFenceManager::HasNonFenceWallAtPost(const LayerVertex *post)
{
    cIPartitionManager *partitions = World()->GetPartitions();
    cIWallGraph *graph = partitions->GraphForKind(7);
    cIWallVertex *vertex = graph->FindVertex(&post->x);
    if (vertex == nullptr) {
        return false;
    }
    cIWallEdge *first = vertex->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const float *other = edge->DestVertex()->Position();
        int32_t otherLevel = 0;
        std::memcpy(&otherLevel, other + 2, sizeof(otherLevel));
        WallSegment seg{*post, LayerVertex{other[0], other[1], otherLevel}};
        uint32_t wallId = partitions->GetWallId(&seg);
        if (!worldcatalog::IsKind1Or3(&wallId)) {
            return true;
        }
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

// ---- WL-F2b helpers & sub-helpers ----

void cFenceManager::CreateLevelGeometry(int32_t level)
{
    const int32_t levelIdx = level - World()->GetMinLevel();
    Level &lvl = mLevels[levelIdx];

    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> fenceRef;
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, fenceRef.AsPPVoid());
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, lvl.mHalfWallRef.AsPPVoid());

    for (int32_t b = 0; b < kBucketCount; ++b) {
        cRZAutoRefCount<nGZSceneGraph::cIShape> shape;
        GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, shape.AsPPVoid());
        lvl.mShapes[b] = shape;
        fenceRef->AddShape(shape.Get());
    }

    cICompositionTreeNode *const levelNode = mLevelNodes[levelIdx].Get();
    if (cISceneManager *const scene = Scene()) {
        scene->AddChildNode(levelNode, fenceRef.Get());
    } else {
        levelNode->AddChild(fenceRef.Get());
    }

    fenceRef->SetShapeFlags(kFenceShapeFlags);
    fenceRef->AddLayer(kLayerWallImposter);
    fenceRef->AddLayer(kLayerProps);
    fenceRef->AddLayer(kLayerShadowMap);
    fenceRef->AddChild(lvl.mHalfWallRef.Get());
    nGZSceneGraph::SetFlagInTree(levelNode, kFenceNodeFlag, 1);
    lvl.mFenceRef = fenceRef;

    for (int32_t b = 0; b < kBucketCount; ++b) {
        GZCOM()->GetClassObject(kFenceGeometryNodeClass, cIFenceGeometryNode::kIid, lvl.mFences[b].AsPPVoid());
        lvl.mFences[b]->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, lvl.mGeometry[b].AsPPVoid());
        lvl.mFences[b]->UnidentifiedSlot3();
        const uint32_t detail = (b == kRegularPostBucket || b == kSecondKindBucket) ? mSectorSize : 1u;
        lvl.mFences[b]->SetDetailLevel(detail);
        lvl.mNeedIndices[b] = false;
        lvl.mNeedVertices[b] = false;
        lvl.mNeedRebuild[b] = false;
        lvl.mIndicesUpdated[b] = false;
    }
}

float __cdecl cFenceManager::ComputeFenceTransform(const FloorEdge *segment, float *translation, float *rotation)
{
    float p0[3]{};
    float p1[3]{};
    worldmath::WithGroundHeight(p0, &segment->point[0].x);
    worldmath::WithGroundHeight(p1, &segment->point[1].x);

    float rect[6];
    EdgeToRect(*segment, rect);
    if (worldheights::SegmentOnDeckFoundation(rect)) {
        p0[2] += kDeckFoundationHeightOffset;
        p1[2] += kDeckFoundationHeightOffset;
    }

    const float dx = p1[0] - p0[0];
    const float dy = p1[1] - p0[1];
    const float dz = p1[2] - p0[2];

    const float angle = static_cast<float>(std::atan2(static_cast<double>(dy), static_cast<double>(dx)));
    const double halfAngle = static_cast<double>(angle * 0.5f);
    const float sinHalf = static_cast<float>(std::sin(halfAngle));
    const float cosHalf = static_cast<float>(std::cos(halfAngle));

    translation[0] = p0[0];
    translation[1] = p0[1];
    translation[2] = p0[2];

    rotation[0] = 0.0f;
    rotation[1] = 0.0f;
    rotation[2] = sinHalf;
    rotation[3] = cosHalf;

    const float len2d = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
    return dz / len2d;
}

void cFenceManager::CreateExtension(const uint32_t *wallId, const FloorEdge *segment)
{
    cRZAutoRefCount<cExplicitShearBoundNode> shearNode(new cExplicitShearBoundNode());
    shearNode->SetFlag(kFenceNodeFlag, true);

    cIWorldDB *const world = World();
    const WallSegment ws = AsWallSegment(*segment);
    const FloorEdge wallSeg = FromWallSegment(world->GetPartitions()->WallSegmentOf(&ws));
    const int32_t levelIdx = wallSeg.point[0].level - world->GetMinLevel();

    float rect[6];
    EdgeToRect(wallSeg, rect);
    int32_t cell[5]{};
    worldrect::CellOfRect(cell, rect);
    const bool isDiagonal = (cell[3] & 0x30) != 0;

    struct AdoptedUnknown {
        cIGZUnknown *ptr = nullptr;
        ~AdoptedUnknown()
        {
            if (ptr != nullptr) {
                ptr->Release();
            }
        }
    } shapeObj;
    mLevels[levelIdx].mFences[0]->FindFenceShape(*wallId, true, isDiagonal, &shapeObj.ptr);
    if (shapeObj.ptr != nullptr) {
        auto *const shape = static_cast<nGZSceneGraph::cIShape *>(shapeObj.ptr);
        nGZSceneGraph::cShapeLodInfo info{};
        shape->GetRenderInfo(&info);
        if (info.mTransformCount == 0 && info.mPartBounds != nullptr && info.mPartBounds[0] != nullptr) {
            cRZAutoRefCount<nGZCompGeom::cIShape> boundShape;
            info.mPartBounds[0]->QueryInterface(kCompGeomShapeIid, boundShape.AsPPVoid());
            if (boundShape) {
                shearNode->SetShape(boundShape.Get());
                float translation[3]{};
                float rotation[4]{};
                const float shear = ComputeFenceTransform(&wallSeg, translation, rotation);
                shearNode->SetTranslation(translation);
                shearNode->SetRotation(rotation);
                shearNode->SetShear(shear);

                cRZAutoRefCount<cIFenceDataExtension> ext(new cFenceDataExtension());
                shearNode->AddExtension(ext->AsExtension());
                ext->SetData(wallSeg, shearNode.Get());

                cICompositionTreeNode *const parent = worldcatalog::IsKind3(wallId)
                                                          ? static_cast<cICompositionTreeNode *>(mLevels[levelIdx].mHalfWallRef.Get())
                                                          : static_cast<cICompositionTreeNode *>(mLevels[levelIdx].mFenceRef.Get());
                Scene()->AddChildNode(parent, shearNode.Get());
                mExtensions[wallSeg] = ext;
            }
        }
    }
}

bool cFenceManager::RemoveExtension(const FloorEdge *segment, uint32_t wallId)
{
    cIWorldDB *const world = World();
    const WallSegment ws = AsWallSegment(*segment);
    const FloorEdge wallSeg = FromWallSegment(world->GetPartitions()->WallSegmentOf(&ws));
    const int32_t levelIdx = wallSeg.point[0].level - world->GetMinLevel();

    auto it = mExtensions.find(wallSeg);
    if (it != mExtensions.end()) {
        cRZAutoRefCount<cIFenceDataExtension> ext = it->second;
        FloorEdge unusedSeg{{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}};
        if (nGZSceneGraph::cIObjectGraphNode *const node = ext->GetData(&unusedSeg)) {
            cICompositionTreeNode *const parent = worldcatalog::IsKind3(&wallId)
                                                      ? static_cast<cICompositionTreeNode *>(mLevels[levelIdx].mHalfWallRef.Get())
                                                      : static_cast<cICompositionTreeNode *>(mLevels[levelIdx].mFenceRef.Get());
            parent->RemoveChild(static_cast<cICompositionTreeNode *>(node));
            mExtensions.erase(it);
            return true;
        }
    }
    return false;
}

void cFenceManager::BindSegmentMaterials(const FloorEdge *segment, const uint32_t *wallId)
{
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const int32_t levelIdx = segment->point[0].level - world->GetMinLevel();
    Level &lvl = mLevels[levelIdx];

    const uint32_t baseBucket =
        worldcatalog::IsKind2(wallId) ? static_cast<uint32_t>(kSecondKindBucket) : BucketForSegment(segment, kSegmentBuckets);
    const bool isKind3 = worldcatalog::IsKind3(wallId);
    const int32_t buckets[2] = {
        static_cast<int32_t>(isKind3 ? baseBucket + kHalfWallOffset : baseBucket),
        isKind3 ? kHalfWallPostBucket : kRegularPostBucket,
    };

    for (int32_t b : buckets) {
        GeometrySubsetNames subsets;
        if (!lvl.mFences[b]->ListSubsetNames(segment, wallId, &subsets)) {
            continue;
        }
        float p0[3]{};
        float p1[3]{};
        worldmath::WithGroundHeight(p0, &segment->point[0].x);
        worldmath::WithGroundHeight(p1, &segment->point[1].x);

        float sampleX = 0.0f;
        float sampleY = 0.0f;
        for (const GeometrySubsetName &entry : subsets) {
            SubsetSamplePoint(entry.mValue, p0, p1, sampleX, sampleY);
            const LayerVertex samplePos{sampleX, sampleY, segment->point[0].level};
            const uint16_t room = static_cast<uint16_t>(partitions->GetRoomAtPosition(&samplePos.x, 0, false));
            const uint32_t lightKey = static_cast<uint32_t>(SkySampleKey(room));

            cRZAutoRefCount<nGZSceneGraph::cIShape> shape = lvl.mShapes[b];
            nGZSceneGraph::cShapeLodInfo info{};
            shape->GetRenderInfo(&info);
            if (info.mPartCount == 0) {
                shape->AddPart(lvl.mGeometry[b].Get(), 0);
            }
            const char *const subsetName = entry.mName.c_str();
            const char *const matName = entry.mMaterial.c_str();
            shape->BindMaterial(matName, subsetName);
            shape->AddRenderGroup(kLayerWallImposter, subsetName);
            shape->AddRenderGroup(kLayerProps, subsetName);
            shape->AddRenderGroup(kLayerShadowMap, subsetName);
            shape->SetRenderGroupMask(1, subsetName);
            shape->SetSubsetWord(lightKey, subsetName);
        }
    }
}

bool __cdecl cFenceManager::IsDirectChild(const cICompositionTreeNode *parent, cICompositionTreeNode *child)
{
    return child != nullptr && child->GetParent() == parent;
}

void __cdecl cFenceManager::SetCutawayMaterials(nGZSceneGraph::cIShapeRefNode *refNode, bool wallsUp)
{
    const nGZSceneGraph::cShapeRange shapes = refNode->GetShapes();
    for (nGZSceneGraph::cIShape **it = shapes.mFirst; it != shapes.mEnd; ++it) {
        cRZAutoRefCount<nGZSceneGraph::cIShape> shape(*it);
        cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> geom(
            static_cast<nGZSceneGraph::cIGeometryNode *>(shape->FirstPartObject2()));
        if (!geom) {
            continue;
        }
        nGZSceneGraph::cGeometrySubsetRange subsetRange{};
        geom->GetSubsetNames(&subsetRange);
        auto *const cur = static_cast<nGZSceneGraph::cIGeometryIterator<const char *> *>(subsetRange.mCursor);
        auto *const end = static_cast<nGZSceneGraph::cIGeometryIterator<const char *> *>(subsetRange.mEnd);
        while (!cur->IsEqual(end)) {
            const std::string subset(cur->Get());
            if (ContainsIgnoreCase(subset, kToggleWallsToken)) {
                const char *const matPtr = shape->MaterialNameOf(subset.c_str());
                const std::string mat(matPtr);
                if (!wallsUp) {
                    if (EndsWithIgnoreCase(mat, kWallsUpSuffix)) {
                        std::string updated = mat.substr(0, mat.size() - std::strlen(kWallsUpSuffix));
                        updated += kWallsDownSuffix;
                        shape->BindMaterial(updated.c_str(), subset.c_str());
                    }
                } else {
                    if (EndsWithIgnoreCase(mat, kWallsDownSuffix)) {
                        std::string updated = mat.substr(0, mat.size() - std::strlen(kWallsDownSuffix));
                        updated += kWallsUpSuffix;
                        shape->BindMaterial(updated.c_str(), subset.c_str());
                    }
                }
            }
            cur->Next();
        }
        if (subsetRange.mEnd != nullptr) {
            subsetRange.mEnd->Release();
        }
        if (subsetRange.mBegin != nullptr) {
            subsetRange.mBegin->Release();
        }
        if (subsetRange.mCursor != nullptr) {
            subsetRange.mCursor->Release();
        }
    }
}

void cFenceManager::UpdateLevelCutaway(int32_t level, bool show)
{
    cIWorldDB *const world = World();
    (void)world->GetPartitions(); // mirrors original call (result discarded)
    const int32_t levelIdx = level - world->GetMinLevel();
    if (levelIdx < 0 || static_cast<size_t>(levelIdx) >= mLevels.size()) {
        return;
    }
    Level &lvl = mLevels[levelIdx];
    nGZSceneGraph::cIShapeRefNode *const fenceRef = lvl.mFenceRef.Get();
    if (fenceRef == nullptr) {
        return;
    }
    const uint32_t count = fenceRef->ShapeCount();
    SetCutawayMaterials(fenceRef, show);
    if (!show) {
        if (count == static_cast<uint32_t>(kBucketCount)) {
            for (int32_t b = kHalfWallOffset; b < kBucketCount; ++b) {
                if (fenceRef->HasShape(lvl.mShapes[b].Get())) {
                    fenceRef->RemoveShape(lvl.mShapes[b].Get());
                }
            }
        }
        if (IsDirectChild(fenceRef, lvl.mHalfWallRef.Get())) {
            fenceRef->RemoveChild(lvl.mHalfWallRef.Get());
        }
    } else {
        if (count < static_cast<uint32_t>(kBucketCount)) {
            for (int32_t b = kHalfWallOffset; b < kBucketCount; ++b) {
                fenceRef->AddShape(lvl.mShapes[b].Get());
            }
        }
        if (!IsDirectChild(fenceRef, lvl.mHalfWallRef.Get())) {
            Scene()->AddChildNode(fenceRef, lvl.mHalfWallRef.Get());
        }
    }
}

void cFenceManager::UpdateSegmentWeatherLight(const FloorEdge *segment, const uint32_t *wallId)
{
    cIWorldDB *const world = World();
    nTSWorld::cIWorldOutsideSupport *const outside = world->GetOutsideSupport();
    const uint32_t levelIdx = static_cast<uint32_t>(segment->point[0].level - world->GetMinLevel());
    if (levelIdx >= mLevels.size()) {
        return;
    }
    Level &lvl = mLevels[levelIdx];

    const uint32_t baseBucket =
        worldcatalog::IsKind2(wallId) ? static_cast<uint32_t>(kSecondKindBucket) : BucketForSegment(segment, kSegmentBuckets);
    const bool isKind3 = worldcatalog::IsKind3(wallId);
    const int32_t buckets[2] = {
        static_cast<int32_t>(isKind3 ? baseBucket + kHalfWallOffset : baseBucket),
        isKind3 ? kHalfWallPostBucket : kRegularPostBucket,
    };

    for (int32_t b : buckets) {
        GeometrySubsetNames subsets;
        if (!lvl.mFences[b] || !lvl.mFences[b]->ListSubsetNames(segment, wallId, &subsets)) {
            continue;
        }
        float p0[3]{};
        float p1[3]{};
        worldmath::WithGroundHeight(p0, &segment->point[0].x);
        worldmath::WithGroundHeight(p1, &segment->point[1].x);

        float sampleX = 0.0f;
        float sampleY = 0.0f;
        for (const GeometrySubsetName &entry : subsets) {
            SubsetSamplePoint(entry.mValue, p0, p1, sampleX, sampleY);
            cRZAutoRefCount<nGZSceneGraph::cIShape> shape = lvl.mShapes[b];
            const nTSWorld::WorldPoint pt{sampleX, sampleY, segment->point[0].level};
            if (mWeatherLit && outside->IsOutsideAt(&pt)) {
                shape->AddRenderGroup(kWeatherLightGroup, entry.mName.c_str());
            } else {
                shape->RemoveRenderGroup(kWeatherLightGroup, entry.mName.c_str());
            }
        }
    }
}

void cFenceManager::UpdateWeatherLight()
{
    const cRZAutoRefCount<cIGZUnknown> weather(static_cast<cIGZUnknown *>(TSGlobals()->GetWeatherInfo()));
    cIPartitionManager *const partitions = World()->GetPartitions();
    const int32_t panelMode = Toolbar()->PanelMode();
    uint32_t snow = 0;
    if (panelMode != 3 && panelMode != 4 && weather) {
        auto *const info = As<ifaces::cITSWeatherInfo>(weather.Get());
        if (info->GetPrecipitationKind() == 1) {
            snow = info->GetPrecipitationIntensity();
        }
    }
    const bool lit = snow != 0;
    if (lit == mWeatherLit) {
        return;
    }
    mWeatherLit = lit;

    const int32_t segCount = static_cast<int32_t>(partitions->SegmentCount());
    for (int32_t i = 0; i < segCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetSegment(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->GetWallId(&ws);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            UpdateSegmentWeatherLight(&seg, &wallId);
        }
    }

    const int32_t unnamedCount = static_cast<int32_t>(partitions->UnnamedWallCount());
    for (int32_t i = 0; i < unnamedCount; ++i) {
        const FloorEdge seg = FromWallSegment(partitions->GetUnnamedWall(static_cast<uint32_t>(i)));
        const WallSegment ws = AsWallSegment(seg);
        uint32_t wallId = partitions->UnnamedWallId(&ws);
        if (worldcatalog::IsKind2(&wallId)) {
            UpdateSegmentWeatherLight(&seg, &wallId);
        }
    }
}

bool __cdecl cFenceManager::HasFenceWallAtPost(const LayerVertex *post)
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    cIWallGraph *const graph = partitions->GraphForKind(7);
    cIWallVertex *const vertex = graph->FindVertex(&post->x);
    if (vertex == nullptr) {
        return false;
    }
    cIWallEdge *const first = vertex->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const float *const other = edge->DestVertex()->Position();
        int32_t otherLevel = 0;
        std::memcpy(&otherLevel, other + 2, sizeof(otherLevel));
        const WallSegment seg{*post, LayerVertex{other[0], other[1], otherLevel}};
        uint32_t wallId = partitions->GetWallId(&seg);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            return true;
        }
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

bool __cdecl cFenceManager::HasUnnamedWallAtPost(const LayerVertex *post)
{
    return World()->GetPartitions()->HasUnnamedVertex(post);
}

void cFenceManager::UpdatePost(const LayerVertex *post, int32_t bucket)
{
    if (!HasFenceWallAtPost(post) && !HasUnnamedWallAtPost(post)) {
        return;
    }
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const bool hasNonFence = HasNonFenceWallAtPost(post);
    const bool hasPost = partitions->HasPost(post);
    const int32_t levelIdx = post->level - world->GetMinLevel();
    uint32_t postId = partitions->GetPostId(post);
    const int32_t targetBucket = worldcatalog::IsKind3(&postId) ? kHalfWallPostBucket : kRegularPostBucket;
    const int32_t unbuildBucket = (bucket == -1) ? targetBucket : bucket;
    if (hasPost) {
        mLevels[levelIdx].mFences[unbuildBucket]->UnbuildPost(post);
        mLevels[levelIdx].mNeedRebuild[unbuildBucket] = true;
    }
    if (!hasNonFence && hasPost) {
        mLevels[levelIdx].mFences[targetBucket]->BuildPost(&postId, post, false);
        mLevels[levelIdx].mNeedRebuild[targetBucket] = true;
        UpdatePairPost(post);
    }
}

void cFenceManager::UpdatePairPost(const LayerVertex *post)
{
    if (!HasFenceWallAtPost(post) && !HasUnnamedWallAtPost(post)) {
        return;
    }
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const int32_t minLevel = world->GetMinLevel();
    uint32_t postId = partitions->HasPost(post) ? partitions->GetPostId(post) : partitions->BestPostFor(post);
    const bool isFence = worldcatalog::IsKind1Or3(&postId);
    cIWallGraph *const graph = partitions->GraphForKind(isFence ? 7 : 6);
    cIWallVertex *const vertex = graph->FindVertex(&post->x);
    if (vertex == nullptr) {
        return;
    }
    cIWallEdge *const first = vertex->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const float *const other = edge->DestVertex()->Position();
        int32_t otherLevel = 0;
        std::memcpy(&otherLevel, other + 2, sizeof(otherLevel));
        const WallSegment ws{*post, LayerVertex{other[0], other[1], otherLevel}};
        uint32_t wallId = isFence ? partitions->GetWallId(&ws) : partitions->UnnamedWallId(&ws);
        if (worldcatalog::IsKind1Or3(&wallId) || worldcatalog::IsKind2(&wallId)) {
            mPendingMaterials.push_back(PendingFenceMaterial{FromWallSegment(ws), wallId});
            const int32_t levelIdx = post->level - minLevel;
            const int32_t postBucket = worldcatalog::IsKind3(&wallId) ? kHalfWallPostBucket : kRegularPostBucket;
            mLevels[levelIdx].mNeedRebuild[postBucket] = true;
        }
        edge = edge->OnextC();
    } while (edge != first);
}

void cFenceManager::UpdateSegment(const FloorEdge *segment)
{
    RemoveSegment(segment, true);
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const WallSegment ws = AsWallSegment(*segment);
    uint32_t wallId = partitions->GetWallId(&ws);
    if (worldcatalog::IsKind1Or3(&wallId)) {
        AddSegment(segment, &wallId, true);
        mPendingMaterials.push_back(PendingFenceMaterial{*segment, wallId});
        const int32_t bucket = SegmentBucket(segment, &wallId);
        const int32_t levelIdx = segment->point[0].level - world->GetMinLevel();
        mLevels[levelIdx].mNeedRebuild[bucket] = true;
    }
}

void cFenceManager::UpdatePostElevation(const LayerVertex *post)
{
    if (!HasFenceWallAtPost(post) && !HasUnnamedWallAtPost(post)) {
        return;
    }
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const bool hasNonFence = HasNonFenceWallAtPost(post);
    const bool hasPost = partitions->HasPost(post);
    const int32_t levelIdx = post->level - world->GetMinLevel();
    if (!hasNonFence && hasPost) {
        uint32_t postId = partitions->GetPostId(post);
        if (worldcatalog::UnidentifiedQueryD(&postId) == 0) {
            mLevels[levelIdx].mFences[kRegularPostBucket]->SetPostValue(&postId, post);
            mLevels[levelIdx].mNeedVertices[kRegularPostBucket] = true;
        }
    }
}

void cFenceManager::UpdateSegmentElevation(const FloorEdge *segment)
{
    cIWorldDB *const world = World();
    cIPartitionManager *const partitions = world->GetPartitions();
    const WallSegment ws = AsWallSegment(*segment);
    uint32_t wallId = partitions->GetWallId(&ws);
    if (worldcatalog::UnidentifiedQueryD(&wallId) != 0) {
        return;
    }
    const int32_t levelIdx = segment->point[0].level - world->GetMinLevel();
    const int32_t bucket = SegmentBucket(segment, &wallId);
    const int32_t style = static_cast<int32_t>(wallId);
    mLevels[levelIdx].mFences[bucket]->ChangeSegment(segment, &style);
    mLevels[levelIdx].mNeedVertices[bucket] = true;
    mPendingMaterials.push_back(PendingFenceMaterial{*segment, wallId});
    RemoveExtension(segment, wallId);
    CreateExtension(&wallId, segment);
}

void cFenceManager::OnElevationChanged(const LayerVertex *corner)
{
    cIPartitionManager *const partitions = World()->GetPartitions();
    cIWallGraph *const graph = partitions->GraphForKind(7);
    cIWallVertex *const vertex = graph->FindVertex(&corner->x);
    if (vertex == nullptr) {
        return;
    }
    UpdatePostElevation(corner);
    cIWallEdge *const first = vertex->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const float *const other = edge->DestVertex()->Position();
        int32_t otherLevel = 0;
        std::memcpy(&otherLevel, other + 2, sizeof(otherLevel));
        const WallSegment ws{*corner, LayerVertex{other[0], other[1], otherLevel}};
        uint32_t wallId = partitions->GetWallId(&ws);
        if (worldcatalog::IsKind1Or3(&wallId)) {
            const FloorEdge wallSeg = FromWallSegment(partitions->WallSegmentOf(&ws));
            UpdateSegmentElevation(&wallSeg);
        }
        edge = edge->OnextC();
    } while (edge != first);
}

void __cdecl cFenceManager::CacheProductFenceHeight(const char *modelName, uint32_t partKey, cIWorldDB *world,
                                                    bool isPost)
{
    cRZAutoRefCount<cIGZUnknown> shapeObj;
    const std::string ownName = std::string(modelName) + '_' + modelName;
    auto *const sgSys = static_cast<cITSSGSystem *>(GetCachedStateService());
    if (!sgSys->FindShape(ownName.c_str(), shapeObj.AsPPVoid())) {
        const std::string fallbackName = std::string(modelName) + "_fence";
        static_cast<cITSSGSystem *>(GetCachedStateService())->FindShape(fallbackName.c_str(), shapeObj.AsPPVoid());
    }
    if (!shapeObj) {
        return;
    }
    cRZAutoRefCount<cIGZUnknown> containerObj;
    nGZSceneGraph::FillGeometryContainer(static_cast<cICompositionTreeNode *>(shapeObj.Get()), containerObj.AsPPVoid());
    if (!containerObj) {
        return;
    }
    auto *const container = static_cast<nGZSceneGraph::cIGeometryDataContainer *>(containerObj.Get());
    nGZCompGeom::BoundBox box{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    const uint32_t linkageCount = container->CountLinkages();
    for (uint32_t linkage = 0; linkage < linkageCount; ++linkage) {
        const uint32_t pos =
            nGZSceneGraph::FindLinkedElementPosition(container, linkage, kPositionElementUsage, 0, 2);
        if (pos == 0xffffffffu) {
            continue;
        }
        nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<3>> range{};
        nGZSceneGraph::LinkedVectors3(&range, container, linkage, pos);
        while (!range.mCurrent->IsEqual(range.mEnd)) {
            const nGZSceneGraph::cGeometryVector<3> v = range.mCurrent->Get();
            const nGZCompGeom::Vec3 pt{v.v[0], v.v[1], v.v[2]};
            box.Extend(pt);
            range.mCurrent->Next();
        }
        if (range.mEnd != nullptr) {
            range.mEnd->Release();
        }
        if (range.mBegin != nullptr) {
            range.mBegin->Release();
        }
        if (range.mCurrent != nullptr) {
            range.mCurrent->Release();
        }
    }
    if (box.max.x < box.min.x || box.max.y < box.min.y || box.max.z < box.min.z) {
        box = nGZCompGeom::BoundBox{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    }
    const nTSWorld::PartitionRegion region{box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z};
    world->GetPartitions()->SetRegion(partKey, &region, isPost);
}

void __cdecl cFenceManager::CacheCatalogFenceHeights()
{
    cIWorldDB *const world = World();
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();

    const uint32_t fenceCount = catalog->GetFenceCount();
    for (uint32_t i = 0; i < fenceCount; ++i) {
        auto *const fence = static_cast<cIFenceProduct *>(catalog->GetFenceAt(i));
        const char *const postName = fence->Name();
        const uint32_t key = static_cast<cIWallPartEntry *>(fence)->PartKey();
        if (postName != nullptr && postName[0] != '\0') {
            CacheProductFenceHeight(postName, key, world, true);
        } else {
            const char *const railName = fence->RailModelName();
            if (railName != nullptr && railName[0] != '\0') {
                CacheProductFenceHeight(railName, key, world, false);
            }
        }
    }

    const uint32_t archCount = catalog->GetFenceArchCount();
    for (uint32_t i = 0; i < archCount; ++i) {
        auto *const arch = static_cast<cIFenceArchProduct *>(catalog->GetFenceArchAt(i));
        const char *const postName = arch->ArchPostModelName();
        if (postName != nullptr) {
            const uint32_t key = static_cast<cIWallPartEntry *>(arch)->PartKey();
            CacheProductFenceHeight(postName, key, world, true);
        }
    }

    const uint32_t halfWallCount = catalog->GetHalfWallCount();
    for (uint32_t i = 0; i < halfWallCount; ++i) {
        auto *const halfWall = static_cast<cIHalfWallProduct *>(catalog->GetHalfWallAt(i));
        auto *const fenceFace = static_cast<cIFenceFace *>(halfWall);
        const char *const postName = fenceFace->Name();
        const uint32_t key = static_cast<cIWallPartEntry *>(halfWall)->PartKey();
        if (postName != nullptr && postName[0] != '\0') {
            CacheProductFenceHeight(postName, key, world, true);
        } else {
            const char *const railName = fenceFace->RailModelName();
            if (railName != nullptr && railName[0] != '\0') {
                CacheProductFenceHeight(railName, key, world, false);
            }
        }
    }
}

void cFenceManager::RefreshPostFloor(const LayerVertex *post)
{
    cIWorldDB *const world = World();
    auto *const sgSys = static_cast<cITSSGSystem *>(GetCachedStateService());
    if (world == nullptr || sgSys == nullptr) {
        return;
    }
    const int32_t tile3[3] = {
        static_cast<int32_t>(post->x),
        static_cast<int32_t>(post->y),
        post->level + 1,
    };
    auto *const floorMgr = static_cast<cIFloorManager *>(sgSys->GetFloorManager());
    if (floorMgr == nullptr) {
        return;
    }
    worldmath::KindedTile iter{};
    iter.Set(tile3);
    worlditer::TileEdgeIterator edgeView{};
    while (iter.kind < 4) {
        edgeView.index = iter.kind;
        edgeView.tile = {iter.tile[0], iter.tile[1], iter.tile[2]};
        worlditer::TileCoordQuadrant quad{};
        edgeView.Get(&quad);
        const nTSWorld::WorldTile checkTile{quad.x, quad.y, quad.level, 0};
        if (world->IsInside(&checkTile)) {
            const nTSWorld::WorldTile refreshTile{quad.x, quad.y, quad.level, 0x0f};
            floorMgr->RefreshTile(&refreshTile, nullptr);
        }
        iter.Advance();
    }
}

} // namespace nTSSG
