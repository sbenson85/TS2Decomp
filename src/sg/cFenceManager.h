#pragma once
// nTSSG::cFenceManager (lane 261211r, world-lot WL-F2a): the lot's fences. The scene graph system makes it (class
// 0xeab6b59e, interface 0xeab6b591), Inits it, Loads and RebuildAlls it when a lot's scene is built, Updates it every
// frame and Clears it when the lot goes. Per lot level it keeps 13 fence geometry nodes (sg/cFenceGeometryNode.h):
//   0..4  regular fence segments (hashed into 5 buckets by BucketForSegment)
//   5     regular fence posts
//   6     second-kind (pair/arch) fence segments
//   7..11 kind-3 (half-wall) fence segments (hashed into 5 buckets + 7)
//   12    kind-3 (half-wall) fence posts
// plus a per-level composition tree node (mLevelNodes) attached to the scene manager's level frame.
//
//   +0x00 cIFenceManager face (23 slots, 0xdb78c8)    +0x04 cIGZMessageTarget2 face (4 slots, 0xdb7928)
//   +0x08 mRefCount           +0x0c mMessageIds       +0x14 mLoaded            +0x18 mMinLevel
//   +0x1c mLevels (deque<Level>, element 0xd8)        +0x30 mPendingMaterials (vector<PendingMaterial>)
//   +0x3c mLevelNodes (deque<cICompositionTreeNode*>) +0x50 mPostHeights (map<LayerVertex, PostHeightEntry>)
//   +0x58 mPendingSegments    +0x60 mPendingPosts     +0x68 mExtensions
//   +0x70 mSectorSize (2)     +0x74 mWeatherLit
//
// Standalone shape (WL-F2a + WL-F2b): the factory (0x307bb0), constructor (0x3049f0), and class id getter (0x307c10)
// are hooked, so every manager carries our vtables and all 23 + 4 slots, destructors, and private helpers are in
// effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "sg/cFenceDataExtension.h" // cIFenceDataExtension
#include "sg/cFenceGeometryNode.h"  // cIFenceGeometryNode, FloorEdge, FloorEdgeLess
#include "world/cVertexLayer.h"     // LayerVertex, LayerVertexLess

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSWorld {
class cIWorldDB;
} // namespace nTSWorld

namespace nTSSG {

// A queued segment waiting for BindSegmentMaterials in UpdateChanged (0x1c bytes).
struct PendingFenceMaterial {
    FloorEdge mSegment{};
    uint32_t mWallId = 0;
};
static_assert(sizeof(PendingFenceMaterial) == 0x1c, "PendingFenceMaterial size");

// A queued add/restore or remove operation for a fence segment or post (8 bytes).
struct PendingFenceOp {
    uint32_t mId = 0;
    bool mRemove = false;
};
static_assert(sizeof(PendingFenceOp) == 8, "PendingFenceOp size");

// Value stored in mPostHeights (+0x50, tree node size 0x24 = 0x10 header + 0x0c LayerVertex + 0x08 value).
struct PostHeightEntry {
    // UNKNOWN: mPostHeights (+0x50) is cleared in Clear/Load and read at node +0x20 (mHeight) in GetPostHeight
    // (0x308a20); no writer in cFenceManager writes to +0x50, so this first word (+0x1c in the node) is unidentified.
    uint32_t mUnidentified00 = 0;
    float mHeight = 0.0f;
};
static_assert(sizeof(PostHeightEntry) == 8 && offsetof(PostHeightEntry, mHeight) == 4, "PostHeightEntry layout");

// nTSSG::cIFenceManager (interface id 0xeab6b591; vtable 0xdb78c8, 23 slots).
class cIFenceManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeab6b591;

    virtual bool Init() = 0;                                                                   // 3 (0x307d30)
    virtual bool Shutdown() = 0;                                                               // 4 (0x30a200)
    virtual void Clear() = 0;                                                                  // 5 (0x30a570)
    virtual bool AddSegment(const FloorEdge *segment, const uint32_t *wallId, bool now) = 0;   // 6 (0x305830)
    virtual bool RemoveSegment(const FloorEdge *segment, bool now) = 0;                        // 7 (0x308f60)
    virtual bool RestoreFenceSegment(const FloorEdge *segment, const uint32_t *wallId) = 0;    // 8 (0x309090)
    virtual void RemoveFenceSegment(const FloorEdge *segment) = 0;                             // 9 (0x305950)
    virtual bool RestoreFencePost(const nTSWorld::LayerVertex *post, const uint32_t *postId) = 0; // 10 (0x30a120)
    virtual void RemoveFencePost(const nTSWorld::LayerVertex *post) = 0;                       // 11 (0x307c60)
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;                            // 12 (0x309990)
    virtual void Load(int32_t width, int32_t height) = 0;                                      // 13 (0x309ea0)
    virtual void RebuildAll() = 0;                                                             // 14 (0x308320)
    virtual void ResetLevelNodes() = 0;                                                        // 15 (0x306080)
    virtual void UpdateChanged(int32_t level, bool bindMaterials) = 0;                         // 16 (0x309480)
    virtual void Update() = 0;                                                                 // 17 (0x3089e0)
    virtual bool HasPost(const nTSWorld::LayerVertex *post) = 0;                               // 18 (0x308ad0)
    virtual bool HighlightSegment(const FloorEdge *segment, bool highlight) = 0;               // 19 (0x3096c0)
    virtual ~cIFenceManager() = default;                                                       // 20 (0x304e30)
    virtual nGZSceneGraph::cICompositionTreeNode *GetLevelNode(int32_t level) = 0;             // 21 (0x307ae0)
    virtual float GetPostHeight(const nTSWorld::LayerVertex *post) = 0;                        // 22 (0x308a20)
};

class cFenceManager : public cIFenceManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x78;
    static constexpr uint32_t kClassId = 0xeab6b59e;
    static constexpr int32_t kBucketCount = 13;
    static constexpr int32_t kSegmentBuckets = 5;
    static constexpr int32_t kRegularPostBucket = 5;
    static constexpr int32_t kSecondKindBucket = 6;
    static constexpr int32_t kHalfWallOffset = 7;
    static constexpr int32_t kHalfWallPostBucket = 12;

    struct Level {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mFenceRef;                  // +0x00
        cRZAutoRefCount<cIFenceGeometryNode> mFences[kBucketCount];                // +0x04
        cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry[kBucketCount];    // +0x38
        cRZAutoRefCount<nGZSceneGraph::cIShape> mShapes[kBucketCount];             // +0x6c
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mHalfWallRef;               // +0xa0
        bool mNeedRebuild[kBucketCount]{};                                         // +0xa4
        bool mNeedVertices[kBucketCount]{};                                        // +0xb1
        bool mNeedIndices[kBucketCount]{};                                         // +0xbe
        bool mIndicesUpdated[kBucketCount]{};                                      // +0xcb // ORIGINAL-BUG: 0x304930 (loop at 0x3049c0 zeroes +0xa4, +0xb1, +0xbe only, leaving +0xcb uninitialized before UpdateChanged reads it)
    };

    cFenceManager();                    // 0x3049f0
    ~cFenceManager() noexcept override; // 0x304d40 (deleting 0x304e30)
    cFenceManager(const cFenceManager &) = delete;
    cFenceManager &operator=(const cFenceManager &) = delete;

    // 0x307bb0 (__cdecl): COM director factory.
    static cFenceManager *__cdecl Create();

    // cIGZUnknown (both faces share QueryInterface/AddRef/Release).
    bool QueryInterface(uint32_t iid, void **out) override; // 0x308bc0 (+4 thunk 0x308bea)
    uint32_t AddRef() override { return ++mRefCount; }      // 0x145260 folded; not re-hooked
    uint32_t Release() override;                            // 0x308f40 folded with cFloorManager (+4 thunk 0x308f55)

    // cIFenceManager slots 3..19, 21..22.
    bool Init() override;                                                                   // 3 (0x307d30)
    bool Shutdown() override;                                                               // 4 (0x30a200)
    void Clear() override;                                                                  // 5 (0x30a570)
    bool AddSegment(const FloorEdge *segment, const uint32_t *wallId, bool now) override;   // 6 (0x305830)
    bool RemoveSegment(const FloorEdge *segment, bool now) override;                        // 7 (0x308f60)
    bool RestoreFenceSegment(const FloorEdge *segment, const uint32_t *wallId) override;    // 8 (0x309090)
    void RemoveFenceSegment(const FloorEdge *segment) override;                             // 9 (0x305950)
    bool RestoreFencePost(const nTSWorld::LayerVertex *post, const uint32_t *postId) override; // 10 (0x30a120)
    void RemoveFencePost(const nTSWorld::LayerVertex *post) override;                       // 11 (0x307c60)
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;                            // 12 (0x309990)
    void Load(int32_t width, int32_t height) override;                                      // 13 (0x309ea0)
    void RebuildAll() override;                                                             // 14 (0x308320)
    void ResetLevelNodes() override;                                                        // 15 (0x306080)
    void UpdateChanged(int32_t level, bool bindMaterials) override;                         // 16 (0x309480)
    void Update() override;                                                                 // 17 (0x3089e0)
    bool HasPost(const nTSWorld::LayerVertex *post) override;                               // 18 (0x308ad0)
    bool HighlightSegment(const FloorEdge *segment, bool highlight) override;               // 19 (0x3096c0)
    nGZSceneGraph::cICompositionTreeNode *GetLevelNode(int32_t level) override;             // 21 (0x307ae0)
    float GetPostHeight(const nTSWorld::LayerVertex *post) override;                        // 22 (0x308a20)

    // cIGZMessageTarget2 slot 3 (0x306820).
    bool DoMessage(void *message) override;

    // ---- WL-F2a helpers (implemented here) ----
    // 0x305ff0: removes every child from each non-null level node.
    void ClearLevelNodeChildren();
    // 0x306680: creates a level composition node, attaches it to its scene frame, pushes front/back, creates geometry.
    void AddLevel(bool back, int32_t level);
    // 0x309190: pops the front (bottom) or back (top) level and level node.
    void RemoveLevel(bool back);
    // 0x305a40: queues a segment onto its fence geometry node, marks the bucket dirty, appends to mPendingMaterials.
    void QueueSegment(const uint32_t *wallId, const FloorEdge *segment, bool now);
    // 0x3057d0: queues a kind-2 (second-kind) segment onto bucket 6 and marks it dirty.
    void AddSecondSegment(const uint32_t *wallId, const FloorEdge *segment);
    // 0x308c00 (__cdecl): hashes an ordered segment into [0, count).
    static uint32_t __cdecl BucketForSegment(const FloorEdge *segment, uint32_t count);
    // 0x30aa00: applies mPendingSegments and mPendingPosts (show/hide + extensions) and clears both maps.
    void FlushPending();
    // 0x3081f0: calls BindSegmentMaterials for every kind-1/3 and kind-2 segment in the partition manager.
    void BindAllMaterials();
    // 0x3088c0 (__cdecl): true if any wall edge incident on `post` in graph 7 is not a kind-1/3 fence.
    static bool __cdecl HasNonFenceWallAtPost(const nTSWorld::LayerVertex *post);

    // ---- WL-F2b helpers (noinline where caller tests stand in) ----
    // ---- WL-F2b private helpers ----
    // Marked __declspec(noinline) so FenceManager_Core can redirect each helper on both sides via shape::StandIn.
    // 0x3062a0: creates shape-ref nodes, 13 shapes, 13 fence geometry nodes, and attaches them to the level node.
    __declspec(noinline) void CreateLevelGeometry(int32_t level);
    // 0x305b60: creates a cExplicitShearBoundNode + cFenceDataExtension for a segment and records it in mExtensions.
    __declspec(noinline) void CreateExtension(const uint32_t *wallId, const FloorEdge *segment);
    // 0x309290: removes a segment's bound node from its level shape-ref and erases it from mExtensions.
    __declspec(noinline) bool RemoveExtension(const FloorEdge *segment, uint32_t wallId);
    // 0x307e10: binds materials, render groups, and sky-sample light keys on a segment's and its posts' subsets.
    __declspec(noinline) void BindSegmentMaterials(const FloorEdge *segment, const uint32_t *wallId);
    // 0x309d30: toggles wallsup/wallsdown materials and half-wall shapes/children for cutaway mode on a level.
    __declspec(noinline) void UpdateLevelCutaway(int32_t level, bool show);
    // 0x30b470: updates WeatherLight render-group membership across all fence segments when snow state changes.
    __declspec(noinline) void UpdateWeatherLight();
    // 0x30aea0: rebuilds or removes a post on a vertex and refreshes adjacent pair/segment materials.
    __declspec(noinline) void UpdatePost(const nTSWorld::LayerVertex *post, int32_t bucket);
    // 0x30ac20: queues material rebinds and marks post buckets dirty for fence segments incident on a post.
    __declspec(noinline) void UpdatePairPost(const nTSWorld::LayerVertex *post);
    // 0x30b160: removes and re-adds a kind-1/3 fence segment and queues its material rebind.
    __declspec(noinline) void UpdateSegment(const FloorEdge *segment);
    // 0x308c70: updates post and incident fence segment elevations after a terrain/floor corner elevation change.
    __declspec(noinline) void OnElevationChanged(const nTSWorld::LayerVertex *corner);
    // 0x309f00 (__cdecl): caches catalog fence, fence-arch, and half-wall geometry bounds into the partition manager.
    __declspec(noinline) static void __cdecl CacheCatalogFenceHeights();
    // 0x308db0 (__thiscall): refreshes the four floor tiles on level + 1 around a post.
    __declspec(noinline) void RefreshPostFloor(const nTSWorld::LayerVertex *post);

    // ---- WL-F2b sub-helpers ----
    // 0x30a2f0 (__cdecl): computes translation, Z-axis rotation quaternion, and slope shear for a fence segment.
    static float __cdecl ComputeFenceTransform(const FloorEdge *segment, float *translation, float *rotation);
    // 0x3074e0 (__cdecl): computes a fence model's geometry bounding box and stores it via PartitionManager::SetRegion.
    static void __cdecl CacheProductFenceHeight(const char *modelName, uint32_t partKey, nTSWorld::cIWorldDB *world,
                                                bool isPost);
    // 0x304e50 (__cdecl): toggles trailing "wallsup"/"wallsdown" material suffixes on "togglewalls" subsets.
    static void __cdecl SetCutawayMaterials(nGZSceneGraph::cIShapeRefNode *refNode, bool wallsUp);
    // 0x30a680: adds or removes "WeatherLight" render group on a segment's and its posts' subsets based on IsOutsideAt.
    void UpdateSegmentWeatherLight(const FloorEdge *segment, const uint32_t *wallId);
    // 0x308a00 (__cdecl): true if child is non-null and its direct parent is parent.
    static bool __cdecl IsDirectChild(const nGZSceneGraph::cICompositionTreeNode *parent,
                                      nGZSceneGraph::cICompositionTreeNode *child);
    // 0x3079d0 (__cdecl): true if any wall edge incident on post in graph 7 is a kind-1/3 fence.
    static bool __cdecl HasFenceWallAtPost(const nTSWorld::LayerVertex *post);
    // 0x307970 (__cdecl): true if post has an unnamed wall vertex in the partition manager.
    static bool __cdecl HasUnnamedWallAtPost(const nTSWorld::LayerVertex *post);
    // 0x30b050: updates a post's geometry elevation via SetPostValue and marks mNeedVertices.
    void UpdatePostElevation(const nTSWorld::LayerVertex *post);
    // 0x30b2e0: updates a segment's geometry elevation via ChangeSegment, queues material rebind, and rebuilds extension.
    void UpdateSegmentElevation(const FloorEdge *segment);

    uint32_t mRefCount = 0;                                                                   // +0x08
    MessageIdSet mMessageIds;                                                                 // +0x0c
    bool mLoaded = false;                                                                     // +0x14
    int32_t mMinLevel = 0;                                                                    // +0x18
    std::deque<Level> mLevels;                                                                // +0x1c
    std::vector<PendingFenceMaterial> mPendingMaterials;                                      // +0x30
    std::deque<cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode>> mLevelNodes;            // +0x3c
    std::map<nTSWorld::LayerVertex, PostHeightEntry, nTSWorld::LayerVertexLess> mPostHeights; // +0x50
    std::map<FloorEdge, PendingFenceOp, FloorEdgeLess> mPendingSegments;                      // +0x58
    std::map<nTSWorld::LayerVertex, PendingFenceOp, nTSWorld::LayerVertexLess> mPendingPosts; // +0x60
    std::map<FloorEdge, cRZAutoRefCount<cIFenceDataExtension>, FloorEdgeLess> mExtensions;    // +0x68
    uint32_t mSectorSize = 2;                                                                 // +0x70
    bool mWeatherLit = false;                                                                 // +0x74
};

// 0x307c10 (__cdecl): returns cFenceManager::kClassId (0xeab6b59e).
uint32_t __cdecl FenceManagerClassId();

// Hook entry point for the constructor; Create and FenceManagerClassId are hooked directly.
struct cFenceManagerAdapters {
    static cFenceManager *__fastcall Construct(void *memory, void *); // 0x3049f0
};

} // namespace nTSSG
