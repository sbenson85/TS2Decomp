// nTSSG::cFenceManager (lane 261211r, world-lot WL-F2a) differential tests against the original image.
//
// FenceManager_Lifetime: tests Create (0x307bb0), Construct (0x3049f0), FenceManagerClassId (0x307c10),
// QueryInterface (0x308bc0, +4 thunk 0x308bea), AddRef (0x145260 / 0x1448e9), Release (0x308f40 / 0x308f55),
// destructor (0x304d40) and deleting destructor (0x304e30), verifying both vtables (0xdb78c8, 0xdb7928) on construct
// and destroy, plus FreeRecorder on Release-to-zero and initial state (mMessageIds, mSectorSize, mLoaded, mWeatherLit).
//
// FenceManager_Core: randomized differential test driving every cIFenceManager slot (Init, Shutdown, Clear,
// AddSegment, RemoveSegment, RestoreFenceSegment, RemoveFenceSegment, RestoreFencePost, RemoveFencePost, SetLevels,
// Load, RebuildAll, ResetLevelNodes, UpdateChanged, Update, HasPost, HighlightSegment, GetLevelNode, GetPostHeight),
// DoMessage (all 14 message types, unknown type, null, non-standard), and all WL-F2a helpers (ClearLevelNodeChildren,
// AddLevel, RemoveLevel, QueueSegment, AddSecondSegment, BucketForSegment, FlushPending, BindAllMaterials,
// HasNonFenceWallAtPost). The 12 WL-F2b private helpers are stood in on both sides via shape::StandIn
// (logging all arguments; CreateLevelGeometry populates Level with recording fakes for mFences, mGeometry, mShapes)
// and tested individually in the 6 WL-F2b DIFF_TESTs below.
//
// Narrowings (docs/verification.md):
//  - WorldDB, PartitionManager, SceneManager, Toolbar, and PropertyManager are assumed non-null when dereferenced
//    (original dereferences them unchecked: 0x307d30, 0x30a200, 0x30a570, 0x305830, 0x308f60, 0x309480, 0x306820).
//  - Operations indexing mLevels[level - minLevel] or mLevelNodes[level - firstFrame] run with levels inside the
//    allocated range (original indexes both deques unchecked: 0x305a40, 0x308f60, 0x307ae0, 0x309480, 0x3096c0).
//  - WorldDB / PartitionManager / Toolbar getter call counts are not compared on their own (e.g. GetLevelNode 0x307ae0
//    calls LastFrame unused; RebuildAll 0x308320 re-reads GetMaxLevel per loop).
//  - Segment/post operations in SetLevels shrinking levels run after pending maps are drained, and SetLevels runs with
//    valid [minLevel, maxLevel] (minLevel <= maxLevel) after Load.
#include "lotfx.h"

#include "compgeom/CompGeom.h"
#include "free_recorder.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cExplicitShearBoundNode.h"
#include "sg/cFenceDataExtension.h"
#include "sg/cFenceGeometryNode.h"
#include "sg/cFenceManager.h"
#include "sg/cFloorManager.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedIterator.h"
#include "sg/cLightingManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "shape.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldMessageData.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cFenceManager_vftable;
extern "C" const uint8_t ts2_cFenceManager_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFenceManager_vftable=??_7cFenceManager@nTSSG@@6BcIFenceManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceManager_target_vftable=??_7cFenceManager@nTSSG@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kFenceManagerVTable = 0xdb78c8;
constexpr uint32_t kFenceManagerTargetVTable = 0xdb7928;
constexpr uint32_t kFenceExtVTable0 = 0xdb793c;
constexpr uint32_t kFenceExtVTable12 = 0xdb7944;
constexpr uint32_t kFenceExtVTable24 = 0xdb7964;
constexpr uint32_t kFenceExtVTable60 = 0xdb7980;

nTSSG::cFenceDataExtension &FenceExtProbe()
{
    static nTSSG::cFenceDataExtension probe;
    return probe;
}

const vtpair::Entry kPairs[] = {
    {"cFenceManager", kFenceManagerVTable,
     [] { return static_cast<const void *>(&ts2_cFenceManager_vftable); }},
    {"cFenceManager (message target)", kFenceManagerTargetVTable,
     [] { return static_cast<const void *>(&ts2_cFenceManager_target_vftable); }},
    {"cFenceDataExtension (+0)", kFenceExtVTable0,
     [] { return reinterpret_cast<const void *>(shape::VTableAt(&FenceExtProbe(), 0)); }},
    {"cFenceDataExtension (+12)", kFenceExtVTable12,
     [] { return reinterpret_cast<const void *>(shape::VTableAt(&FenceExtProbe(), 12)); }},
    {"cFenceDataExtension (+24)", kFenceExtVTable24,
     [] { return reinterpret_cast<const void *>(shape::VTableAt(&FenceExtProbe(), 24)); }},
    {"cFenceDataExtension (+60)", kFenceExtVTable60,
     [] { return reinterpret_cast<const void *>(shape::VTableAt(&FenceExtProbe(), 60)); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using nGZSceneGraph::cChildRange;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;
using nTSSG::cFenceManager;
using nTSSG::cIFenceGeometryNode;
using nTSSG::cIFenceManager;
using nTSSG::FloorEdge;
using nTSSG::GeometrySubsetName;
using nTSSG::GeometrySubsetNames;
using nTSSG::PendingFenceMaterial;
using nTSSG::PendingFenceOp;
using nTSSG::PostHeightEntry;
using nTSWorld::LayerVertex;
using nTSWorld::LayerVertexList;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using worldstructure::WallSegment;

enum : unsigned { kToolbar = lotfx::kFirstFree, kWorldFake, kPartFake, kOther };
static_assert(uint32_t(kOther) < uint32_t(svcfx::kFakes), "fits");

constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t kWorldDbCell = 0x10cc45c;
constexpr uint32_t kSceneMgrCell = 0x10cc460;
constexpr uint32_t kCompositionNodeClass = 0xfc700d40;
constexpr uint32_t kFencePostDataIid = 0x4b4bcfd9;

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

constexpr uint32_t evText = 0x70, evEdge = 0x71, evVert = 0x72, evStand = 0x73, evFence = 0x74, evGeom = 0x75,
                   evShape = 0x76, evNode = 0x77, evPart = 0x78, evStep = 0x79, evProp = 0x7a;

std::mt19937 gRng;

uint32_t Bits(float f)
{
    uint32_t w = 0;
    std::memcpy(&w, &f, 4);
    return w;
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

void LogEdge(const FloorEdge *e)
{
    Ev(evEdge);
    if (!e) return Ev(0xffffffff);
    Ev(Bits(e->point[0].x)), Ev(Bits(e->point[0].y)), Ev(uint32_t(e->point[0].level));
    Ev(Bits(e->point[1].x)), Ev(Bits(e->point[1].y)), Ev(uint32_t(e->point[1].level));
}

void LogVert(const LayerVertex *v)
{
    Ev(evVert);
    if (!v) return Ev(0xffffffff);
    Ev(Bits(v->x)), Ev(Bits(v->y)), Ev(uint32_t(v->level));
}

template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

// ---- Catalog wall part entries (real worldcatalog::Kind / IsKind1Or3 / IsKind2 / IsKind3 run on these) ----

class FakeWallPartEntry : public cIWallPartEntry {
public:
    int32_t mKind = 0;
    explicit FakeWallPartEntry(int32_t k) : mKind(k) {}
    void UnidentifiedSlot0() override { std::abort(); }
    void UnidentifiedSlot1() override { std::abort(); }
    void UnidentifiedSlot2() override { std::abort(); }
    void UnidentifiedSlot3() override { std::abort(); }
    void UnidentifiedSlot4() override { std::abort(); }
    void UnidentifiedSlot5() override { std::abort(); }
    void UnidentifiedSlot6() override { std::abort(); }
    void UnidentifiedSlot7() override { std::abort(); }
    void UnidentifiedSlot8() override { std::abort(); }
    void UnidentifiedSlot9() override { std::abort(); }
    void UnidentifiedSlot10() override { std::abort(); }
    void UnidentifiedSlot11() override { std::abort(); }
    void UnidentifiedSlot12() override { std::abort(); }
    void UnidentifiedSlot13() override { std::abort(); }
    void UnidentifiedSlot14() override { std::abort(); }
    void UnidentifiedSlot15() override { std::abort(); }
    void UnidentifiedSlot16() override { std::abort(); }
    void UnidentifiedSlot17() override { std::abort(); }
    void SetSide(uint32_t) override { std::abort(); }
    void UnidentifiedSlot19() override { std::abort(); }
    void UnidentifiedSlot20() override { std::abort(); }
    void UnidentifiedSlot21() override { std::abort(); }
    void CreatePart(uint32_t, void **) override { std::abort(); }
    uint32_t PartKey() override { return 0; }
    int32_t Kind() override { return mKind; }
    uint8_t UnidentifiedQueryA() override { return 0; }
    uint8_t UnidentifiedQueryB() override { return 0; }
    uint8_t UnidentifiedQueryC() override { return 0; }
    uint8_t UnidentifiedQueryD() override { return 0; }
    uint8_t UnidentifiedQueryE() override { return 0; }
    void UnidentifiedSlot30() override { std::abort(); }
    void UnidentifiedSlot31() override { std::abort(); }
    int32_t GraphRole() override { return 0; }
    void UnidentifiedSlot33() override { std::abort(); }
    void UnidentifiedSlot34() override { std::abort(); }
    uint8_t IsSolid() override { return 0; }
    uint8_t DividesRoomKind2() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
    uint8_t DividesRoomKind0() override { return 0; }
    void UnidentifiedSlot39() override { std::abort(); }
    uint8_t UsesRoleGraphs() override { return 0; }
};

FakeWallPartEntry gWallPartKind0(0); // normal wall
FakeWallPartEntry gWallPartKind1(1); // regular fence
FakeWallPartEntry gWallPartKind2(2); // arch / second-kind
FakeWallPartEntry gWallPartKind3(3); // half-wall fence

// Wall IDs: 100->kind 0, 101->kind 1, 102->kind 2, 103->kind 3, 199->null (kind -1)
uint32_t CatalogFindWallPart(Obj *, uint32_t *a)
{
    const uint32_t id = a[0];
    if (id == 100) return P(&gWallPartKind0);
    if (id == 101) return P(&gWallPartKind1);
    if (id == 102) return P(&gWallPartKind2);
    if (id == 103) return P(&gWallPartKind3);
    return 0;
}

// ---- Recording fakes for Level's mFences, mGeometry, mShapes, and mLevelNodes ----

class FakeFenceNode final : public cIFenceGeometryNode {
public:
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    bool mHasPostResult = false;
    bool mListNonEmpty = true;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    void UnidentifiedSlot3() override {}
    void UpdateChangedVertices() override { Ev(evFence), Ev(mId), Ev(4); }
    void UpdateChangedIndices() override { Ev(evFence), Ev(mId), Ev(5); }
    bool AddSegment(const FloorEdge *seg, const int32_t *style, bool now) override
    {
        Ev(evFence), Ev(mId), Ev(6), LogEdge(seg), Ev(style ? uint32_t(*style) : 0xffffffff), Ev(now);
        return true;
    }
    void RemoveSegment(const FloorEdge *seg, bool now) override
    {
        Ev(evFence), Ev(mId), Ev(7), LogEdge(seg), Ev(now);
    }
    bool BuildPost(const uint32_t *id, const LayerVertex *post, bool second) override
    {
        Ev(evFence), Ev(mId), Ev(8), Ev(id ? *id : 0xffffffff), LogVert(post), Ev(second);
        return true;
    }
    void UnbuildPost(const LayerVertex *post) override { Ev(evFence), Ev(mId), Ev(9), LogVert(post); }
    void ChangeSegment(const FloorEdge *seg, const int32_t *style) override
    {
        Ev(evFence), Ev(mId), Ev(10), LogEdge(seg), Ev(style ? uint32_t(*style) : 0xffffffff);
    }
    void SetPostValue(const uint32_t *val, const LayerVertex *post) override
    {
        Ev(evFence), Ev(mId), Ev(11), Ev(val ? *val : 0xffffffff), LogVert(post);
    }
    bool AddSecondSegment(const FloorEdge *seg, const int32_t *style) override
    {
        Ev(evFence), Ev(mId), Ev(12), LogEdge(seg), Ev(style ? uint32_t(*style) : 0xffffffff);
        return true;
    }
    void RemoveSecondSegment(const FloorEdge *seg) override { Ev(evFence), Ev(mId), Ev(13), LogEdge(seg); }
    bool ShowSegment(const FloorEdge *seg, int32_t /*unused*/) override
    {
        // Narrowing (0x348b90): cFenceGeometryNode::ShowSegment ignores its 2nd arg; 0x30aa00 passes a map-node address.
        Ev(evFence), Ev(mId), Ev(14), LogEdge(seg);
        return true;
    }
    void HideSegment(const FloorEdge *seg) override { Ev(evFence), Ev(mId), Ev(15), LogEdge(seg); }
    bool ShowPost(const LayerVertex *post, int32_t /*unused*/) override
    {
        // Narrowing (0x349780): cFenceGeometryNode::ShowPost ignores its 2nd arg; 0x30aa00 passes a map-node address.
        Ev(evFence), Ev(mId), Ev(16), LogVert(post);
        return true;
    }
    void HidePost(const LayerVertex *post) override { Ev(evFence), Ev(mId), Ev(17), LogVert(post); }
    void SetDetailLevel(uint32_t level) override { Ev(evFence), Ev(mId), Ev(18), Ev(level); }
    void ClearChanged() override { Ev(evFence), Ev(mId), Ev(19); }
    bool ListSubsetNames(const FloorEdge *seg, const uint32_t *id, GeometrySubsetNames *out) override
    {
        Ev(evFence), Ev(mId), Ev(20), LogEdge(seg), Ev(id ? *id : 0xffffffff);
        if (!mListNonEmpty) return false;
        GeometrySubsetName a;
        a.mName.assign("fence_sub_a");
        a.mMaterial.assign("fence_mat_a");
        a.mValue = 0;
        GeometrySubsetName b;
        b.mName.assign("fence_sub_b_long_subset_name_past_sso");
        b.mMaterial.assign("fence_mat_b");
        b.mValue = 0;
        out->push_back(a);
        out->push_back(b);
        return true;
    }
    bool HasPost(const LayerVertex *post) const override
    {
        Ev(evFence), Ev(mId), Ev(21), LogVert(post);
        return mHasPostResult;
    }
    void FindFenceShape(uint32_t id, bool first, bool second, cIGZUnknown **out) override
    {
        Ev(evFence), Ev(mId), Ev(22), Ev(id), Ev(first), Ev(second);
        if (out) *out = nullptr;
    }
    void MarkChanged(const char *name) override { Ev(evFence), Ev(mId), Ev(23), LogText(name); }
};

// Minimal fake for cIGeometryNode (slot 34 = Rebuild) and cIShape (slots 36 = AddRenderGroup, 38 = RemoveRenderGroup).
struct FakeGeomNode {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
};
struct FakeShape {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
};
struct FakeTreeNode {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    std::vector<cICompositionTreeNode *> mChildren;
};

uint32_t __fastcall FakeGeomAddRef(FakeGeomNode *g, void *) { return ++g->mRefs; }
uint32_t __fastcall FakeGeomRelease(FakeGeomNode *g, void *) { return --g->mRefs; }
void __fastcall FakeGeomRebuild(FakeGeomNode *g, void *) { Ev(evGeom), Ev(g->mId), Ev(34); }

uint32_t __fastcall FakeShapeAddRef(FakeShape *s, void *) { return ++s->mRefs; }
uint32_t __fastcall FakeShapeRelease(FakeShape *s, void *) { return --s->mRefs; }
uint32_t __fastcall FakeShapeAddRG(FakeShape *s, void *, const char *group, const char *subset)
{
    Ev(evShape), Ev(s->mId), Ev(36), LogText(group), LogText(subset);
    return 1;
}
uint32_t __fastcall FakeShapeRemoveRG(FakeShape *s, void *, const char *group, const char *subset)
{
    Ev(evShape), Ev(s->mId), Ev(38), LogText(group), LogText(subset);
    return 1;
}

uint32_t __fastcall FakeTreeAddRef(FakeTreeNode *n, void *) { return ++n->mRefs; }
uint32_t __fastcall FakeTreeRelease(FakeTreeNode *n, void *) { return --n->mRefs; }
bool __fastcall FakeTreeHasChildren(FakeTreeNode *n, void *) { return !n->mChildren.empty(); }
cChildRange *__fastcall FakeTreeGetChildren(FakeTreeNode *n, void *, cChildRange *out)
{
    std::memset(out, 0, sizeof(*out));
    out->mCurrent = n->mChildren.empty() ? nullptr : n->mChildren.front();
    return out;
}
void __fastcall FakeTreeRemoveChild(FakeTreeNode *n, void *, cICompositionTreeNode *child)
{
    Ev(evNode), Ev(n->mId), Ev(46), Ev(reinterpret_cast<FakeTreeNode *>(child)->mId);
    auto it = std::find(n->mChildren.begin(), n->mChildren.end(), child);
    if (it != n->mChildren.end()) n->mChildren.erase(it);
}

const void *gFakeGeomVt[40]{};
const void *gFakeShapeVt[44]{};
const void *gFakeTreeVt[64]{};

void InitMiniVtables()
{
    gFakeGeomVt[1] = reinterpret_cast<const void *>(&FakeGeomAddRef);
    gFakeGeomVt[2] = reinterpret_cast<const void *>(&FakeGeomRelease);
    gFakeGeomVt[34] = reinterpret_cast<const void *>(&FakeGeomRebuild);

    gFakeShapeVt[1] = reinterpret_cast<const void *>(&FakeShapeAddRef);
    gFakeShapeVt[2] = reinterpret_cast<const void *>(&FakeShapeRelease);
    gFakeShapeVt[36] = reinterpret_cast<const void *>(&FakeShapeAddRG);
    gFakeShapeVt[38] = reinterpret_cast<const void *>(&FakeShapeRemoveRG);

    gFakeTreeVt[1] = reinterpret_cast<const void *>(&FakeTreeAddRef);
    gFakeTreeVt[2] = reinterpret_cast<const void *>(&FakeTreeRelease);
    gFakeTreeVt[42] = reinterpret_cast<const void *>(&FakeTreeGetChildren);
    gFakeTreeVt[46] = reinterpret_cast<const void *>(&FakeTreeRemoveChild);
    gFakeTreeVt[52] = reinterpret_cast<const void *>(&FakeTreeHasChildren);
}

constexpr unsigned kPoolSize = 512;
FakeFenceNode gFencePool[kPoolSize];
FakeGeomNode gGeomPool[kPoolSize];
FakeShape gShapePool[kPoolSize];
FakeTreeNode gTreePool[64];
unsigned gNextFence, gNextGeom, gNextShape, gNextTree;

void ResetPools()
{
    gNextFence = gNextGeom = gNextShape = gNextTree = 0;
    for (unsigned i = 0; i < kPoolSize; ++i) {
        gFencePool[i].mId = i + 1;
        gFencePool[i].mRefs = 0;
        gFencePool[i].mHasPostResult = (i & 1) != 0;
        gFencePool[i].mListNonEmpty = (i % 3) != 0;
        gGeomPool[i].vptr = gFakeGeomVt;
        gGeomPool[i].mId = i + 1;
        gGeomPool[i].mRefs = 0;
        gShapePool[i].vptr = gFakeShapeVt;
        gShapePool[i].mId = i + 1;
        gShapePool[i].mRefs = 0;
    }
    for (unsigned i = 0; i < 64; ++i) {
        gTreePool[i].vptr = gFakeTreeVt;
        gTreePool[i].mId = i + 1;
        gTreePool[i].mRefs = 0;
        gTreePool[i].mChildren.clear();
    }
}

uint32_t TreeNodeId(const void *p)
{
    if (!p) return 0;
    return reinterpret_cast<const FakeTreeNode *>(p)->mId;
}

uint32_t FenceNodeId(const void *p)
{
    if (!p) return 0;
    return reinterpret_cast<const FakeFenceNode *>(p)->mId;
}

uint32_t ClassObject(Obj *self, uint32_t *a)
{
    if (a[0] != kCompositionNodeClass) return lotfx::ClassObject(self, a);
    if (gNextTree >= 64) std::abort();
    FakeTreeNode &node = gTreePool[gNextTree++];
    node.mRefs = 1;
    *At<void *>(a[2]) = &node;
    Ev(evNode), Ev(100), Ev(node.mId);
    return 1;
}

// ---- Fake WorldDB + PartitionManager + WallGraph ----

struct FakeWallEntry {
    WallSegment seg;
    uint32_t id;
    bool hasRecord;
    uint16_t roomA;
    uint16_t roomB;
};

struct FakeGraphVertex;
struct FakeGraphEdge : nTSWorld::cIWallEdge {
    FakeGraphVertex *mDest = nullptr;
    FakeGraphEdge *mNext = nullptr;

    nTSWorld::cIWallSection *SetOwner(nTSWorld::cIWallSection *) override { return nullptr; }
    int32_t SetIndex(int32_t) override { return 0; }
    nTSWorld::cIWallVertex *SetVertex(nTSWorld::cIWallVertex *) override { return nullptr; }
    nTSWorld::cIWallVertex *SetDestVertex(nTSWorld::cIWallVertex *) override { return nullptr; }
    nTSWorld::cIWallEdge *SetOnext(nTSWorld::cIWallEdge *) override { return nullptr; }
    void SetFlag(uint32_t) override {}
    nTSWorld::cIWallEdge *Rot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *Sym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *Onext() override { return mNext; }
    nTSWorld::cIWallEdge *OnextC() const override { return mNext; }
    nTSWorld::cIWallEdge *RotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnext() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextC() const override { return nullptr; }
    nTSWorld::cIWallSection *Owner() override { return nullptr; }
    int32_t Index() override { return 0; }
    float Angle() override { return 0; }
    float ReverseAngle() override { return 0; }
    int32_t AngleDegrees() override { return 0; }
    int32_t ReverseAngleDegrees() override { return 0; }
    uint8_t Flag() override { return 0; }
    nTSWorld::cIWallVertex *Vertex() override { return nullptr; }
    nTSWorld::cIWallVertex *DestVertex() override;
};

struct FakeGraphVertex : nTSWorld::cIWallVertex {
    LayerVertex mPos{};
    FakeGraphEdge *mFirst = nullptr;

    int32_t SetId(int32_t id) override { return id; }
    uint32_t SetPosition(const void *) override { return 0; }
    void AddEdge(nTSWorld::cIWallEdge *) override {}
    void RemoveEdge(nTSWorld::cIWallEdge *) override {}
    int32_t Id() override { return 0; }
    float *Position() override { return &mPos.x; }
    int32_t EdgeCount() override { return 0; }
    nTSWorld::cIWallEdge *FirstEdge() override { return mFirst; }
    nTSWorld::cIWallEdge *EdgeForAngle(float) override { return nullptr; }
};

nTSWorld::cIWallVertex *FakeGraphEdge::DestVertex() { return mDest; }

struct WorldState {
    int32_t minLevel = 0;
    int32_t maxLevel = 2;
    int32_t minX = 0, maxX = 4, minY = 0, maxY = 4;
    int32_t activeLevel = 0;
    int32_t wallMode = 0;
    std::vector<FakeWallEntry> walls;
    std::vector<std::pair<WallSegment, uint32_t>> unnamed;
    std::vector<std::pair<LayerVertex, uint32_t>> posts;
    bool pruneReturnsTrue = true;
    uint16_t vertexRoom = 1;
    // Small graph for HasNonFenceWallAtPost (graph 7):
    FakeGraphVertex graphOrigin{};
    FakeGraphVertex graphDestA{};
    FakeGraphVertex graphDestB{};
    FakeGraphEdge graphEdgeA{};
    FakeGraphEdge graphEdgeB{};
    bool graphHasVertex = false;
    uint32_t graphEdgeAId = 101;
    uint32_t graphEdgeBId = 101;
} gWorld;

// Minimal fake cIWallGraph (slot 10 = FindVertex)
struct FakeWallGraph {
    const void *const *vptr = nullptr;
};
const void *gFakeWallGraphVt[16]{};
FakeWallGraph gFakeWallGraph{};

nTSWorld::cIWallVertex *__fastcall FakeGraphFindVertex(FakeWallGraph *, void *, const float *pos)
{
    if (!gWorld.graphHasVertex) return nullptr;
    int32_t lvl = 0;
    std::memcpy(&lvl, pos + 2, 4);
    if (pos[0] == gWorld.graphOrigin.mPos.x && pos[1] == gWorld.graphOrigin.mPos.y && lvl == gWorld.graphOrigin.mPos.level) {
        return &gWorld.graphOrigin;
    }
    return nullptr;
}

bool SameVert(const LayerVertex &a, const LayerVertex &b)
{
    return a.x == b.x && a.y == b.y && a.level == b.level;
}
bool SameSeg(const WallSegment &a, const WallSegment &b)
{
    return (SameVert(a.from, b.from) && SameVert(a.to, b.to)) || (SameVert(a.from, b.to) && SameVert(a.to, b.from));
}

// WorldDB fake slots
uint32_t WorldGetPartitions(Obj *, uint32_t *) { return P(&F(kPartFake)); }
uint32_t WorldIsInside(Obj *, uint32_t *a)
{
    const auto *t = At<nTSWorld::WorldTile>(a[0]);
    return (t->x >= gWorld.minX && t->x < gWorld.maxX && t->y >= gWorld.minY && t->y < gWorld.maxY) ? 1u : 0u;
}
uint32_t WorldGetMinLevel(Obj *, uint32_t *) { return uint32_t(gWorld.minLevel); }
uint32_t WorldGetMaxLevel(Obj *, uint32_t *) { return uint32_t(gWorld.maxLevel); }
uint32_t WorldGetLevelCount(Obj *, uint32_t *) { return uint32_t(gWorld.maxLevel - gWorld.minLevel + 1); }

// PartitionManager fake slots
uint32_t PartRemoveWall(Obj *, uint32_t *a)
{
    Ev(evPart), Ev(15), LogEdge(At<FloorEdge>(a[0]));
    return 1;
}
uint32_t PartRemovePostAs(Obj *, uint32_t *a)
{
    Ev(evPart), Ev(32), LogVert(At<LayerVertex>(a[0])), Ev(a[1]);
    return 1;
}
uint32_t PartGraphForKind(Obj *, uint32_t *a)
{
    Ev(evPart), Ev(40), Ev(a[0]);
    return P(&gFakeWallGraph);
}
uint32_t PartWallHasRecord(Obj *, uint32_t *a)
{
    const auto *s = At<WallSegment>(a[0]);
    for (const auto &w : gWorld.walls)
        if (SameSeg(w.seg, *s)) return w.hasRecord ? 1u : 0u;
    return 0;
}
uint32_t PartHasWallSegment(Obj *, uint32_t *a)
{
    const auto *s = At<WallSegment>(a[0]);
    for (const auto &w : gWorld.walls)
        if (SameSeg(w.seg, *s)) return 1u;
    return 0;
}
uint32_t PartWallSegmentOf(Obj *, uint32_t *a)
{
    auto *out = At<WallSegment>(a[0]);
    const auto *in = At<WallSegment>(a[1]);
    *out = *in;
    return a[0];
}
uint32_t PartGetWallId(Obj *, uint32_t *a)
{
    const auto *s = At<WallSegment>(a[0]);
    if (gWorld.graphHasVertex) {
        if (SameVert(s->from, gWorld.graphOrigin.mPos) && SameVert(s->to, gWorld.graphDestA.mPos))
            return gWorld.graphEdgeAId;
        if (SameVert(s->from, gWorld.graphOrigin.mPos) && SameVert(s->to, gWorld.graphDestB.mPos))
            return gWorld.graphEdgeBId;
    }
    for (const auto &w : gWorld.walls)
        if (SameSeg(w.seg, *s)) return w.id;
    return 100;
}
uint32_t PartSegmentCount(Obj *, uint32_t *) { return uint32_t(gWorld.walls.size()); }
uint32_t PartGetSegment(Obj *, uint32_t *a)
{
    auto *out = At<WallSegment>(a[0]);
    *out = gWorld.walls[a[1]].seg;
    return a[0];
}
uint32_t PartHasPost(Obj *, uint32_t *a)
{
    const auto *v = At<LayerVertex>(a[0]);
    for (const auto &p : gWorld.posts)
        if (SameVert(p.first, *v)) return 1u;
    return 0;
}
uint32_t PartPrunePosts(Obj *, uint32_t *a)
{
    if (!gWorld.pruneReturnsTrue) return 0;
    auto *out = At<LayerVertexList>(a[0]);
    for (const auto &p : gWorld.posts) out->push_back(p.first);
    return 1;
}
uint32_t PartGetPostId(Obj *, uint32_t *a)
{
    const auto *v = At<LayerVertex>(a[0]);
    for (const auto &p : gWorld.posts)
        if (SameVert(p.first, *v)) return p.second;
    return 101;
}
uint32_t PartUnnamedCount(Obj *, uint32_t *) { return uint32_t(gWorld.unnamed.size()); }
uint32_t PartGetUnnamed(Obj *, uint32_t *a)
{
    auto *out = At<WallSegment>(a[0]);
    *out = gWorld.unnamed[a[1]].first;
    return a[0];
}
uint32_t PartUnnamedSegment(Obj *, uint32_t *a)
{
    auto *out = At<WallSegment>(a[0]);
    const auto *in = At<WallSegment>(a[1]);
    *out = *in;
    return a[0];
}
uint32_t PartUnnamedWallId(Obj *, uint32_t *a)
{
    const auto *s = At<WallSegment>(a[0]);
    for (const auto &u : gWorld.unnamed)
        if (SameSeg(u.first, *s)) return u.second;
    return 100;
}
uint32_t PartGetRoomAtPos(Obj *, uint32_t *a)
{
    const float *p = At<float>(a[0]);
    // Return deterministic room id based on x/y so both sides match and room-match & mismatch both hit.
    int32_t ix = int32_t(p[0]);
    int32_t iy = int32_t(p[1]);
    return uint32_t((ix + iy) & 3);
}

// Toolbar fake
uint32_t ToolbarLevel(Obj *, uint32_t *) { return uint32_t(gWorld.activeLevel); }
uint32_t ToolbarView(Obj *, uint32_t *) { return uint32_t(gWorld.wallMode); }

// PropertyManager fake
uint32_t PropAddNotif(Obj *, uint32_t *a)
{
    Ev(evProp), Ev(4), Ev(a[1]), LogText(At<GZServiceString>(a[2])->c_str());
    const auto *any = At<gz::AnyUint32>(a[3]);
    Ev(any ? any->mValue : 0xffffffff);
    return 1;
}
uint32_t PropRemoveNotif(Obj *, uint32_t *a)
{
    Ev(evProp), Ev(5), Ev(a[1]), LogText(At<GZServiceString>(a[2])->c_str());
    return 1;
}

// ---- Stand-ins for the 12 WL-F2b unported private helpers + ResetShapesInTree ----

void __fastcall StandCreateLevelGeometry(cFenceManager *self, void *, int32_t level)
{
    Ev(evStand), Ev(0x3062a0), Ev(uint32_t(level));
    const int32_t idx = level - gWorld.minLevel;
    if (idx >= 0 && idx < int32_t(self->mLevels.size())) {
        cFenceManager::Level &lvl = self->mLevels[idx];
        for (int b = 0; b < cFenceManager::kBucketCount; ++b) {
            if (gNextFence >= kPoolSize) std::abort();
            FakeFenceNode &fn = gFencePool[gNextFence++];
            FakeGeomNode &gn = gGeomPool[gNextGeom++];
            FakeShape &sn = gShapePool[gNextShape++];
            lvl.mFences[b] = &fn;
            lvl.mGeometry[b] = reinterpret_cast<cIGeometryNode *>(&gn);
            lvl.mShapes[b] = reinterpret_cast<cIShape *>(&sn);
            // Narrowing (0x3049c0): original Level::Level (0x304930) only zeroes mNeedRebuild/mNeedVertices/mNeedIndices
            // (+0xa4/+0xb1/+0xbe) and leaves mIndicesUpdated (+0xcb..+0xd7) uninitialized; clear it here so both sides start clean.
            lvl.mIndicesUpdated[b] = false;
        }
    }
}

void __fastcall StandCreateExtension(cFenceManager *, void *, const uint32_t *wallId, const FloorEdge *seg)
{
    Ev(evStand), Ev(0x305b60), Ev(wallId ? *wallId : 0xffffffff), LogEdge(seg);
}

bool __fastcall StandRemoveExtension(cFenceManager *, void *, const FloorEdge *seg, uint32_t wallId)
{
    Ev(evStand), Ev(0x309290), LogEdge(seg), Ev(wallId);
    return true;
}

void __fastcall StandBindSegmentMaterials(cFenceManager *, void *, const FloorEdge *seg, const uint32_t *wallId)
{
    Ev(evStand), Ev(0x307e10), LogEdge(seg), Ev(wallId ? *wallId : 0xffffffff);
}

void __fastcall StandUpdateLevelCutaway(cFenceManager *, void *, int32_t level, bool show)
{
    Ev(evStand), Ev(0x309d30), Ev(uint32_t(level)), Ev(show);
}

void __fastcall StandUpdateWeatherLight(cFenceManager *, void *) { Ev(evStand), Ev(0x30b470); }

void __fastcall StandUpdatePost(cFenceManager *, void *, const LayerVertex *post, int32_t bucket)
{
    Ev(evStand), Ev(0x30aea0), LogVert(post), Ev(uint32_t(bucket));
}

void __fastcall StandUpdatePairPost(cFenceManager *, void *, const LayerVertex *post)
{
    Ev(evStand), Ev(0x30ac20), LogVert(post);
}

void __fastcall StandUpdateSegment(cFenceManager *, void *, const FloorEdge *seg)
{
    Ev(evStand), Ev(0x30b160), LogEdge(seg);
}

void __fastcall StandOnElevationChanged(cFenceManager *, void *, const LayerVertex *corner)
{
    Ev(evStand), Ev(0x308c70), LogVert(corner);
}

void __cdecl StandCacheCatalogFenceHeights() { Ev(evStand), Ev(0x309f00); }

void __fastcall StandRefreshPostFloor(cFenceManager *, void *, const LayerVertex *post)
{
    Ev(evStand), Ev(0x308db0), LogVert(post);
}

// Stand-in for nGZSceneGraph::ResetShapesInTree (0xae7e60, docs/verification.md: separate scene-graph helper).
void __cdecl StandResetShapesInTree(cICompositionTreeNode *node) { Ev(evStand), Ev(0xae7e60), Ev(TreeNodeId(node)); }

// ---- Message data helpers for DoMessage ----

struct TestWallAddSpec : nTSWorld::cWallAddSpec {
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == kIid || riid == 1) {
            *ppv = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
};

struct TestWallRemoveSpec : nTSWorld::cWallRemoveSpec {
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == kIid || riid == 1) {
            *ppv = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
};

struct TestElevChange : nTSWorld::cFloorElevationChange {
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == kIid || riid == 1) {
            *ppv = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
};

struct TestPostData : nTSWorld::cWorldDBMessageData {
    uint32_t mId = 0;
    LayerVertex mPost{};
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == kFencePostDataIid || riid == 1) {
            *ppv = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
};

struct NonStandardMessage : cIGZUnknown {
    uint32_t refs = 1;
    bool QueryInterface(uint32_t, void **out) override
    {
        if (out) *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
};

// ---- State snapshot ----

void DumpManager(Blob &out, const cFenceManager *m)
{
    out.push_back(m->mRefCount);
    out.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) out.push_back(id);
    out.push_back(m->mLoaded ? 1u : 0u);
    out.push_back(uint32_t(m->mMinLevel));
    out.push_back(m->mSectorSize);
    out.push_back(m->mWeatherLit ? 1u : 0u);

    out.push_back(uint32_t(m->mLevels.size()));
    for (const auto &lvl : m->mLevels) {
        for (int b = 0; b < cFenceManager::kBucketCount; ++b) {
            out.push_back(FenceNodeId(lvl.mFences[b].Get()));
            out.push_back((lvl.mNeedRebuild[b] ? 1u : 0u) | (lvl.mNeedVertices[b] ? 2u : 0u) |
                          (lvl.mNeedIndices[b] ? 4u : 0u) | (lvl.mIndicesUpdated[b] ? 8u : 0u));
        }
    }

    out.push_back(uint32_t(m->mLevelNodes.size()));
    for (const auto &n : m->mLevelNodes) out.push_back(TreeNodeId(n.Get()));

    out.push_back(uint32_t(m->mPendingMaterials.size()));
    for (const auto &pm : m->mPendingMaterials) {
        out.push_back(Bits(pm.mSegment.point[0].x));
        out.push_back(Bits(pm.mSegment.point[0].y));
        out.push_back(uint32_t(pm.mSegment.point[0].level));
        out.push_back(Bits(pm.mSegment.point[1].x));
        out.push_back(Bits(pm.mSegment.point[1].y));
        out.push_back(uint32_t(pm.mSegment.point[1].level));
        out.push_back(pm.mWallId);
    }

    out.push_back(uint32_t(m->mPendingSegments.size()));
    for (const auto &kv : m->mPendingSegments) {
        out.push_back(Bits(kv.first.point[0].x));
        out.push_back(Bits(kv.first.point[0].y));
        out.push_back(uint32_t(kv.first.point[0].level));
        out.push_back(Bits(kv.first.point[1].x));
        out.push_back(Bits(kv.first.point[1].y));
        out.push_back(uint32_t(kv.first.point[1].level));
        out.push_back(kv.second.mId);
        out.push_back(kv.second.mRemove ? 1u : 0u);
    }

    out.push_back(uint32_t(m->mPendingPosts.size()));
    for (const auto &kv : m->mPendingPosts) {
        out.push_back(Bits(kv.first.x));
        out.push_back(Bits(kv.first.y));
        out.push_back(uint32_t(kv.first.level));
        out.push_back(kv.second.mId);
        out.push_back(kv.second.mRemove ? 1u : 0u);
    }

    out.push_back(uint32_t(m->mPostHeights.size()));
    for (const auto &kv : m->mPostHeights) {
        out.push_back(Bits(kv.first.x));
        out.push_back(Bits(kv.first.y));
        out.push_back(uint32_t(kv.first.level));
        out.push_back(Bits(kv.second.mHeight));
    }
}

void SetupFixture(svcfx::Globals &cells)
{
    InitMiniVtables();
    gFakeWallGraphVt[10] = reinterpret_cast<const void *>(&FakeGraphFindVertex);
    gFakeWallGraph.vptr = gFakeWallGraphVt;

    lotfx::Build();
    F(lotfx::kSceneManager).Set(19, 0, uint32_t(gWorld.minLevel));
    F(lotfx::kSceneManager).Set(20, 0, uint32_t(gWorld.maxLevel));

    F(lotfx::kFramework).Set(3, "ddp", 0, &ClassObject);
    F(lotfx::kCatalog).Set(19, "d", 0, &CatalogFindWallPart);

    // Property manager service (0x0ac1887e / 0x6bb22f38) and WorldDB service (0x4a037ee3 / 0x49ff7d6f)
    lotfx::ProvideService(0x0ac1887e, lotfx::kSettings);
    lotfx::ProvideService(0x4a037ee3, kWorldFake);
    F(lotfx::kSettings).Set(4, "pdxx", 0, &PropAddNotif);
    F(lotfx::kSettings).Set(5, "pdx", 0, &PropRemoveNotif);

    // WorldDB fake (cached at 0x10cc45c)
    F(kWorldFake).Set(39, 0, 0, &WorldGetPartitions);
    F(kWorldFake).Set(71, "x", 0, &WorldIsInside);
    F(kWorldFake).Set(88, 0, 0, &WorldGetMinLevel);
    F(kWorldFake).Set(89, 0, 0, &WorldGetMaxLevel);
    F(kWorldFake).Set(90, 0, 0, &WorldGetLevelCount);

    // PartitionManager fake
    F(kPartFake).Set(15, "x", 0, &PartRemoveWall);
    F(kPartFake).Set(32, "xd", 0, &PartRemovePostAs);
    F(kPartFake).Set(40, "d", 0, &PartGraphForKind);
    F(kPartFake).Set(41, "x", 0, &PartWallHasRecord);
    F(kPartFake).Set(44, "x", 0, &PartHasWallSegment);
    F(kPartFake).Set(49, "xx", 0, &PartWallSegmentOf);
    F(kPartFake).Set(50, "x", 0, &PartGetWallId);
    F(kPartFake).Set(55, 0, 0, &PartSegmentCount);
    F(kPartFake).Set(56, "xd", 0, &PartGetSegment);
    F(kPartFake).Set(59, "x", 0, &PartHasPost);
    F(kPartFake).Set(61, "x", 0, &PartPrunePosts);
    F(kPartFake).Set(65, "x", 0, &PartGetPostId);
    F(kPartFake).Set(66, 0, 0, &PartUnnamedCount);
    F(kPartFake).Set(67, "xd", 0, &PartGetUnnamed);
    F(kPartFake).Set(73, "xx", 0, &PartUnnamedSegment);
    F(kPartFake).Set(74, "x", 0, &PartUnnamedWallId);
    F(kPartFake).Set(80, "xdd", 0, &PartGetRoomAtPos);

    // Toolbar fake (cached at 0x10cc28c)
    F(kToolbar).Set(26, 0, 0, &ToolbarLevel);
    F(kToolbar).Set(28, 0, 0, &ToolbarView);

    cells.SetWord(kWorldDbCell, P(&F(kWorldFake)));
    cells.SetWord(0x10cc298, P(&F(kWorldFake)));
    cells.SetWord(kToolbarCell, P(&F(kToolbar)));
    cells.SetWord(kSceneMgrCell, P(&F(lotfx::kSceneManager)));
}

void SeedWorld(uint32_t seed)
{
    gRng.seed(seed);
    gWorld = WorldState{};
    gWorld.minLevel = int32_t(gRng() % 3) - 1; // -1, 0, 1
    gWorld.maxLevel = gWorld.minLevel + 1 + int32_t(gRng() % 2);
    gWorld.activeLevel = gWorld.minLevel + int32_t(gRng() % uint32_t(gWorld.maxLevel - gWorld.minLevel + 1));
    gWorld.wallMode = int32_t(gRng() % 2);
    gWorld.pruneReturnsTrue = (gRng() % 5) != 0;

    static constexpr uint32_t kIds[] = {100, 101, 102, 103, 199};
    const unsigned nWalls = 2 + (gRng() % 5);
    for (unsigned i = 0; i < nWalls; ++i) {
        int32_t lvl = gWorld.minLevel + int32_t(gRng() % uint32_t(gWorld.maxLevel - gWorld.minLevel + 1));
        float x = float(gRng() % 5);
        float y = float(gRng() % 5);
        bool horiz = (gRng() & 1) != 0;
        WallSegment s{{x, y, lvl}, {horiz ? x + 1.0f : x, horiz ? y : y + 1.0f, lvl}};
        if (gRng() & 1) std::swap(s.from, s.to);
        gWorld.walls.push_back({s, kIds[gRng() % 5], (gRng() % 4) != 0, 0, 1});
    }

    const unsigned nUnnamed = gRng() % 3;
    for (unsigned i = 0; i < nUnnamed; ++i) {
        int32_t lvl = gWorld.minLevel + int32_t(gRng() % uint32_t(gWorld.maxLevel - gWorld.minLevel + 1));
        float x = float(gRng() % 4);
        float y = float(gRng() % 4);
        WallSegment s{{x, y, lvl}, {x + 1.0f, y, lvl}};
        gWorld.unnamed.push_back({s, (gRng() & 1) ? 102u : 100u});
    }

    const unsigned nPosts = 1 + (gRng() % 4);
    for (unsigned i = 0; i < nPosts; ++i) {
        int32_t lvl = gWorld.minLevel + int32_t(gRng() % uint32_t(gWorld.maxLevel - gWorld.minLevel + 1));
        LayerVertex v{float(gRng() % 4), float(gRng() % 4), lvl};
        gWorld.posts.push_back({v, kIds[gRng() % 5]});
    }

    gWorld.graphHasVertex = (gRng() & 1) != 0;
    if (gWorld.graphHasVertex && !gWorld.posts.empty()) {
        gWorld.graphOrigin.mPos = gWorld.posts[0].first;
        gWorld.graphDestA.mPos = {gWorld.graphOrigin.mPos.x + 1.0f, gWorld.graphOrigin.mPos.y, gWorld.graphOrigin.mPos.level};
        gWorld.graphDestB.mPos = {gWorld.graphOrigin.mPos.x, gWorld.graphOrigin.mPos.y + 1.0f, gWorld.graphOrigin.mPos.level};
        gWorld.graphEdgeA.mDest = &gWorld.graphDestA;
        gWorld.graphEdgeB.mDest = &gWorld.graphDestB;
        gWorld.graphEdgeA.mNext = &gWorld.graphEdgeB;
        gWorld.graphEdgeB.mNext = &gWorld.graphEdgeA;
        gWorld.graphOrigin.mFirst = &gWorld.graphEdgeA;
        gWorld.graphEdgeAId = (gRng() & 1) ? 101u : 103u;
        gWorld.graphEdgeBId = (gRng() & 1) ? 100u : 101u;
    }
}

Blob RunOneSeed(difftest::Context &ctx, uint32_t seed, bool ours)
{
    Blob out;
    svcfx::Globals cells;
    SeedWorld(seed);
    SetupFixture(cells);
    ResetPools();

    cFenceManager *mgr = ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
    cIFenceManager *face0 = static_cast<cIFenceManager *>(mgr);
    cIGZMessageTarget2 *face4 = static_cast<cIGZMessageTarget2 *>(mgr);

    const vtpair::Side side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
    // Check vtables on construct
    out.push_back(vtpair::IsTableOf(shape::VTableAt(mgr, 0), side, kFenceManagerVTable) ? 1u : 0u);
    out.push_back(vtpair::IsTableOf(shape::VTableAt(mgr, 4), side, kFenceManagerTargetVTable) ? 1u : 0u);

    // Reference counting & QI on both faces
    out.push_back(face0->AddRef());
    out.push_back(face4->AddRef());
    void *qiOut = nullptr;
    out.push_back(face0->QueryInterface(1, &qiOut) ? 1u : 0u);
    out.push_back(qiOut == face0 ? 1u : 0u);
    out.push_back(face0->Release());
    qiOut = nullptr;
    out.push_back(face4->QueryInterface(cIFenceManager::kIid, &qiOut) ? 1u : 0u);
    out.push_back(qiOut == face0 ? 1u : 0u);
    out.push_back(face4->Release());
    qiOut = reinterpret_cast<void *>(0x12345678);
    out.push_back(face0->QueryInterface(0x452294aa, &qiOut) ? 1u : 0u); // unknown IID (not accepted)
    out.push_back(face0->QueryInterface(cIFenceManager::kIid, nullptr) ? 1u : 0u);
    out.push_back(face4->Release()); // refcount back to 1

    // Init
    out.push_back(face0->Init() ? 1u : 0u);

    // Load + attach a child to level node 0 to exercise ClearLevelNodeChildren on a second Load
    face0->Load(4, 4);
    if (!mgr->mLevelNodes.empty()) {
        auto *tn = reinterpret_cast<FakeTreeNode *>(mgr->mLevelNodes[0].Get());
        tn->mChildren.push_back(reinterpret_cast<cICompositionTreeNode *>(&gTreePool[60]));
        tn->mChildren.push_back(reinterpret_cast<cICompositionTreeNode *>(&gTreePool[61]));
    }
    // Populate mPostHeights directly to exercise GetPostHeight hit & miss + Load clearing it
    LayerVertex phKey{1.0f, 2.0f, gWorld.minLevel};
    LayerVertex phMiss{9.0f, 9.0f, gWorld.minLevel};
    mgr->mPostHeights.emplace(phKey, PostHeightEntry{0, 2.75f});
    out.push_back(Bits(face0->GetPostHeight(&phKey)));
    out.push_back(Bits(face0->GetPostHeight(&phMiss)));
    face0->Load(4, 4);
    out.push_back(Bits(face0->GetPostHeight(&phKey))); // cleared by Load

    // Update while unloaded (should be no-op)
    face0->Update();

    // RebuildAll (sets mLoaded = true, populates mLevels via StandCreateLevelGeometry, runs invalid walls, unnamed, posts, Rebuild, BindAllMaterials, ResetShapesInTree)
    face0->RebuildAll();
    DumpManager(out, mgr);

    // GetLevelNode
    out.push_back(TreeNodeId(face0->GetLevelNode(gWorld.minLevel)));
    out.push_back(TreeNodeId(face0->GetLevelNode(gWorld.maxLevel)));

    // HasPost (in-range, out-of-range low/high, and null fence node)
    LayerVertex hpIn{1.0f, 1.0f, gWorld.minLevel};
    LayerVertex hpOutLow{1.0f, 1.0f, gWorld.minLevel - 1};
    LayerVertex hpOutHigh{1.0f, 1.0f, gWorld.maxLevel + 1};
    out.push_back(face0->HasPost(&hpIn) ? 1u : 0u);
    out.push_back(face0->HasPost(&hpOutLow) ? 1u : 0u);
    out.push_back(face0->HasPost(&hpOutHigh) ? 1u : 0u);

    // AddSegment (in-bounds fence, half-wall, non-fence, missing wall, out-of-bounds)
    if (!gWorld.walls.empty()) {
        FloorEdge e0;
        e0.point[0] = {gWorld.walls[0].seg.from.x, gWorld.walls[0].seg.from.y, gWorld.walls[0].seg.from.level};
        e0.point[1] = {gWorld.walls[0].seg.to.x, gWorld.walls[0].seg.to.y, gWorld.walls[0].seg.to.level};
        uint32_t id1 = 101, id3 = 103, id0 = 100;
        out.push_back(face0->AddSegment(&e0, &id1, (seed & 1) != 0) ? 1u : 0u);
        out.push_back(face0->AddSegment(&e0, &id3, false) ? 1u : 0u);
        out.push_back(face0->AddSegment(&e0, &id0, false) ? 1u : 0u);
        out.push_back(face0->RemoveSegment(&e0, (seed & 2) != 0) ? 1u : 0u);
        out.push_back(face0->HighlightSegment(&e0, true) ? 1u : 0u);
        out.push_back(face0->HighlightSegment(&e0, false) ? 1u : 0u);
    }
    FloorEdge missingEdge{{{9.0f, 9.0f, gWorld.minLevel}, {10.0f, 9.0f, gWorld.minLevel}}};
    uint32_t id1 = 101;
    out.push_back(face0->AddSegment(&missingEdge, &id1, false) ? 1u : 0u);
    out.push_back(face0->RemoveSegment(&missingEdge, false) ? 1u : 0u);
    out.push_back(face0->HighlightSegment(&missingEdge, true) ? 1u : 0u);

    // RestoreFenceSegment / RemoveFenceSegment / RestoreFencePost / RemoveFencePost (all cancel & re-insert paths)
    FloorEdge segA{{{1.0f, 1.0f, gWorld.minLevel}, {2.0f, 1.0f, gWorld.minLevel}}};
    FloorEdge segARev{{{2.0f, 1.0f, gWorld.minLevel}, {1.0f, 1.0f, gWorld.minLevel}}};
    FloorEdge segB{{{2.0f, 2.0f, gWorld.minLevel}, {2.0f, 3.0f, gWorld.minLevel}}};
    uint32_t segId = 101;
    out.push_back(face0->RestoreFenceSegment(&segA, &segId) ? 1u : 0u); // insert add
    out.push_back(face0->RestoreFenceSegment(&segARev, &segId) ? 1u : 0u); // already add -> false
    face0->RemoveFenceSegment(&segARev); // cancels add
    face0->RemoveFenceSegment(&segA); // insert remove
    face0->RemoveFenceSegment(&segARev); // already remove -> noop
    out.push_back(face0->RestoreFenceSegment(&segA, &segId) ? 1u : 0u); // cancels remove -> false
    out.push_back(face0->RestoreFenceSegment(&segA, &segId) ? 1u : 0u); // insert add for FlushPending
    face0->RemoveFenceSegment(&segB); // insert remove for FlushPending

    LayerVertex postA = gWorld.posts[0].first;
    LayerVertex postB{3.0f, 3.0f, gWorld.minLevel};
    uint32_t postId = 101;
    out.push_back(face0->RestoreFencePost(&postA, &postId) ? 1u : 0u);
    out.push_back(face0->RestoreFencePost(&postA, &postId) ? 1u : 0u);
    face0->RemoveFencePost(&postA);
    face0->RemoveFencePost(&postA);
    face0->RemoveFencePost(&postA);
    out.push_back(face0->RestoreFencePost(&postA, &postId) ? 1u : 0u);
    out.push_back(face0->RestoreFencePost(&postA, &postId) ? 1u : 0u); // add for FlushPending
    face0->RemoveFencePost(&postB); // remove for FlushPending

    // Exercise all 4 dirty flags in UpdateChanged via Update + a second UpdateChanged
    if (!mgr->mLevels.empty()) {
        mgr->mLevels[0].mNeedRebuild[0] = true;
        mgr->mLevels[0].mNeedVertices[1] = true;
        mgr->mLevels[0].mNeedIndices[2] = true;
        mgr->mLevels[0].mIndicesUpdated[3] = true;
    }
    face0->Update(); // FlushPending + UpdateChanged(-786, true)
    face0->UpdateChanged(0, false); // clears mIndicesUpdated set in previous UpdateChanged

    // DoMessage: null, non-standard, unknown, and all 14 subscribed messages
    out.push_back(face4->DoMessage(nullptr) ? 1u : 0u);
    NonStandardMessage nonStd;
    out.push_back(face4->DoMessage(&nonStd) ? 1u : 0u);

    auto SendMsg = [&](uint32_t type, uint32_t d1 = 0, uint32_t d2 = 0, cIGZUnknown *unk = nullptr,
                       void *v2 = nullptr, bool hasD2 = false) {
        cRZMessage2Standard msg;
        msg.AddRef();
        msg.SetType(type);
        msg.SetData1(d1);
        if (hasD2) {
            msg.SetVoid2(v2);
        } else {
            msg.SetData2(d2);
        }
        if (unk) msg.SetIGZUnknown(unk);
        out.push_back(face4->DoMessage(&msg) ? 1u : 0u);
    };

    SendMsg(0xdeadbeef); // unknown type
    SendMsg(kMsgViewChanged, uint32_t(gWorld.minLevel), seed & 1);
    SendMsg(kMsgWeatherA);
    SendMsg(kMsgWeatherB);
    SendMsg(kMsgWeatherC);
    SendMsg(kMsgWeatherD);
    SendMsg(kMsgRoomChanged, seed & 3);

    {
        TestPostData pd;
        pd.mRefCount = 1;
        pd.mId = (seed & 1) ? 103u : 101u;
        pd.mPost = gWorld.posts[0].first;
        SendMsg(kMsgPostAdded, 0, 0, &pd);
        SendMsg(kMsgPostRemoved, 0, 0, &pd);
        SendMsg(kMsgPostChanged, 0, 0, &pd);
    }
    {
        TestWallAddSpec spec;
        spec.mRefCount = 1;
        spec.mSegment = gWorld.walls[0].seg;
        spec.mId = 101;
        SendMsg(kMsgWallAdded, 0, 0, &spec);
        spec.mId = 102;
        SendMsg(kMsgWallAdded, 0, 0, &spec);
        spec.mId = 100;
        SendMsg(kMsgWallAdded, 0, 0, &spec);
    }
    {
        TestWallRemoveSpec spec;
        spec.mRefCount = 1;
        spec.mSegment = gWorld.walls[0].seg;
        spec.mId = 100;
        SendMsg(kMsgWallRemoved, 0, 0, &spec);
        spec.mId = 101;
        SendMsg(kMsgWallRemoved, 0, 0, &spec); // ignored for fence
        SendMsg(kMsgWallRemoving, 0, 0, &spec);
        spec.mId = 102;
        SendMsg(kMsgWallRemoving, 0, 0, &spec);
        spec.mId = 100;
        SendMsg(kMsgWallRemoving, 0, 0, &spec);
    }
    {
        TestElevChange elev;
        elev.mRefCount = 1;
        elev.mX = 1;
        elev.mY = 2;
        elev.mLevel = gWorld.minLevel + 1;
        SendMsg(kMsgFloorElevation, 0, 0, &elev);
    }
    {
        gz::AnyUint32 sectorVal(4);
        SendMsg(kMsgSectorSize, 0, 0, nullptr, &sectorVal, true);
        SendMsg(kMsgSectorSize, 0, 0, nullptr, nullptr, true); // null value
    }

    // SetLevels: no-op, expand below & above, shrink below & above, disjoint range
    const int32_t origMin = gWorld.minLevel;
    const int32_t origMax = gWorld.maxLevel;
    face0->SetLevels(origMin, origMax); // no-op
    gWorld.minLevel = origMin - 1;
    gWorld.maxLevel = origMax + 1;
    face0->SetLevels(gWorld.minLevel, gWorld.maxLevel); // expand both ends
    DumpManager(out, mgr);
    gWorld.minLevel = origMin;
    gWorld.maxLevel = origMax + 1;
    face0->SetLevels(gWorld.minLevel, gWorld.maxLevel); // shrink bottom only
    DumpManager(out, mgr);
    gWorld.maxLevel = origMax;
    face0->SetLevels(gWorld.minLevel, gWorld.maxLevel); // shrink top only
    DumpManager(out, mgr);
    gWorld.minLevel = origMax + 5;
    gWorld.maxLevel = origMax + 6;
    face0->SetLevels(gWorld.minLevel, gWorld.maxLevel); // disjoint range
    gWorld.minLevel = origMin;
    gWorld.maxLevel = origMax;
    face0->SetLevels(gWorld.minLevel, gWorld.maxLevel);

    DumpManager(out, mgr);

    // Clear + Shutdown + final Release (frees manager); on odd seeds run Shutdown with non-empty mLevelNodes
    if ((seed & 1) == 0) {
        face0->Clear();
    }
    out.push_back(face0->Shutdown() ? 1u : 0u);
    DumpManager(out, mgr);

    svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
    {
        difftest::FreeRecorder frees;
        out.push_back(face0->Release());
        frees.Stop();
        out.push_back(frees.Freed(mgr) ? 1u : 0u);
    }

    svcfx::CaptureFakes(out);
    out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return out;
}

} // namespace

DIFF_TEST(FenceManager_Lifetime, 0x3049f0)
{
    lotfx::Scope scope;
    Blob a, b;
    for (int side = 0; side < 2; ++side) {
        const bool ours = side == 1;
        const vtpair::Side vtSide = ours ? vtpair::Side::Ours : vtpair::Side::Original;
        Blob &out = ours ? b : a;

        // FenceManagerClassId (0x307c10)
        const uint32_t cid = ours ? nTSSG::FenceManagerClassId() : ctx.Original<uint32_t(__cdecl *)()>(0x307c10)();
        out.push_back(cid);

        // Placement Construct (0x3049f0) + non-deleting dtor (0x304d40)
        alignas(16) uint8_t buf[cFenceManager::kSize];
        std::memset(buf, 0xaa, sizeof(buf));
        cFenceManager *m = ours ? nTSSG::cFenceManagerAdapters::Construct(buf, nullptr)
                                : ctx.Original<cFenceManager *(__fastcall *)(void *, void *)>(0x3049f0)(buf, nullptr);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(m, 0), vtSide, kFenceManagerVTable) ? 1u : 0u);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(m, 4), vtSide, kFenceManagerTargetVTable) ? 1u : 0u);
        DumpManager(out, m);

        if (ours) {
            m->~cFenceManager();
        } else {
            ctx.Original<void(__fastcall *)(void *, void *)>(0x304d40)(m, nullptr);
        }
        out.push_back(vtpair::IsTableOf(shape::VTableAt(buf, 0), vtSide, kFenceManagerVTable) ? 1u : 0u);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(buf, 4), vtSide, kFenceManagerTargetVTable) ? 1u : 0u);

        // Factory Create (0x307bb0) + Release-to-zero deleting destructor (0x304e30)
        cFenceManager *heapMgr = ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
        out.push_back(heapMgr->AddRef());
        difftest::FreeRecorder frees;
        out.push_back(heapMgr->Release());
        frees.Stop();
        out.push_back(frees.Freed(heapMgr) ? 1u : 0u);
    }
    svcfx::Same(ctx, a, b, "lifetime", 0);
}

DIFF_TEST(FenceManager_Core, 0x307bb0)
{
    // Also reached: cFenceManager 0x3049f0, ~cFenceManager 0x304d40, deleting dtor 0x304e30, FenceManagerClassId
    // 0x307c10, QueryInterface 0x308bc0 / 0x308bea, Release 0x308f40 / 0x308f55, Init 0x307d30, Shutdown 0x30a200,
    // Clear 0x30a570, AddSegment 0x305830, RemoveSegment 0x308f60, RestoreFenceSegment 0x309090, RemoveFenceSegment
    // 0x305950, RestoreFencePost 0x30a120, RemoveFencePost 0x307c60, SetLevels 0x309990, Load 0x309ea0, RebuildAll
    // 0x308320, ResetLevelNodes 0x306080, UpdateChanged 0x309480, Update 0x3089e0, HasPost 0x308ad0, HighlightSegment
    // 0x3096c0, GetLevelNode 0x307ae0, GetPostHeight 0x308a20, DoMessage 0x306820, ClearLevelNodeChildren 0x305ff0,
    // AddLevel 0x306680, RemoveLevel 0x309190, QueueSegment 0x305a40, AddSecondSegment 0x3057d0, BucketForSegment
    // 0x308c00, FlushPending 0x30aa00, BindAllMaterials 0x3081f0, HasNonFenceWallAtPost 0x3088c0.
    lotfx::Scope scope;

    // Stand in the 12 WL-F2b private helpers + ResetShapesInTree on BOTH sides (tested individually in the 6 WL-F2b DIFF_TESTs below).
    shape::StandIn p0{0x3062a0u, &cFenceManager::CreateLevelGeometry, &StandCreateLevelGeometry};
    shape::StandIn p1{0x305b60u, &cFenceManager::CreateExtension, &StandCreateExtension};
    shape::StandIn p2{0x309290u, &cFenceManager::RemoveExtension, &StandRemoveExtension};
    shape::StandIn p3{0x307e10u, &cFenceManager::BindSegmentMaterials, &StandBindSegmentMaterials};
    shape::StandIn p4{0x309d30u, &cFenceManager::UpdateLevelCutaway, &StandUpdateLevelCutaway};
    shape::StandIn p5{0x30b470u, &cFenceManager::UpdateWeatherLight, &StandUpdateWeatherLight};
    shape::StandIn p6{0x30aea0u, &cFenceManager::UpdatePost, &StandUpdatePost};
    shape::StandIn p7{0x30ac20u, &cFenceManager::UpdatePairPost, &StandUpdatePairPost};
    shape::StandIn p8{0x30b160u, &cFenceManager::UpdateSegment, &StandUpdateSegment};
    shape::StandIn p9{0x308c70u, &cFenceManager::OnElevationChanged, &StandOnElevationChanged};
    shape::StandIn p10{0x309f00u, &cFenceManager::CacheCatalogFenceHeights, &StandCacheCatalogFenceHeights};
    shape::StandIn p11{0x308db0u, &cFenceManager::RefreshPostFloor, &StandRefreshPostFloor};
    shape::StandIn p12{0xae7e60u, &nGZSceneGraph::ResetShapesInTree, &StandResetShapesInTree};

    constexpr uint32_t kSeeds = 200;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunOneSeed(ctx, seed, false);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunOneSeed(ctx, seed, true);
        if (!svcfx::Same(ctx, a, b, "fence_manager", seed)) break;
    }
}

// ============================================================================
// WL-F2b tests: cFenceDataExtension + all 21 private helpers & sub-helpers
// ============================================================================
namespace helpers_test {

constexpr uint32_t kSgSystemCell = 0x10cc458;
constexpr uint32_t kWorldDbCell2 = 0x10cc298;
constexpr uint32_t kShapeRefClass = 0x65245517;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kFenceGeoClass = 0xcc2a8ea9;
constexpr uint32_t kCompGeomShapeIid = 0xfcfe5320;

enum : uint32_t {
    evHShapeRef = 0x90,
    evHShape = 0x91,
    evHFence = 0x92,
    evHNode = 0x93,
    evHScene = 0x94,
    evHFlagTree = 0x95,
    evHFloor = 0x96,
    evHPart = 0x97,
    evHBound = 0x98,
    evHSgSys = 0x99,
};

// ---- Extended recording fakes for WL-F2b ----

struct HShape;
struct HGeom;
struct HShapeRef;

struct HShape {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    uint32_t mPartCount = 0;
    uint32_t mTransformCount = 0;
    nGZCompGeom::cIBound *mBoundSlot = nullptr;
    nGZCompGeom::cIBound **mPartBoundsPtr = nullptr;
    HGeom *mFirstPart = nullptr;
    std::vector<std::pair<std::string, std::string>> mMaterials;
};

struct HStringIter : nGZSceneGraph::cIGeometryIterator<const char *> {
    uint32_t mRefs = 1;
    const std::vector<std::string> *mItems = nullptr;
    size_t mIdx = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        if (--mRefs == 0) {
            delete this;
            return 0;
        }
        return mRefs;
    }
    cIGeometryIterator *Clone() override
    {
        auto *c = new HStringIter();
        c->mItems = mItems;
        c->mIdx = mIdx;
        return c;
    }
    bool IsEqual(const cIGeometryIterator *other) override
    {
        return mIdx == static_cast<const HStringIter *>(other)->mIdx;
    }
    const char *Get() override { return (*mItems)[mIdx].c_str(); }
    void Next() override { ++mIdx; }
    void Previous() override { --mIdx; }
    void Advance(int32_t n) override { mIdx += n; }
    const char *At(int32_t i) override { return (*mItems)[i].c_str(); }
};

struct HGeom {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    std::vector<std::string> mSubsets;
};

struct HShapeRef {
    const void *const *vptr = nullptr;
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    void *mParent = nullptr;
    std::vector<nGZSceneGraph::cIShape *> mShapes;
    std::vector<void *> mChildren;
};

struct HBound : nGZCompGeom::cIShape {
    uint32_t mId = 0;
    uint32_t mRefs = 1;
    bool mAcceptQI = true;
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Ev(evHBound), Ev(mId), Ev(iid);
        if (mAcceptQI && (iid == kCompGeomShapeIid || iid == 1)) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    bool Clone(uint32_t iid, void **out) override
    {
        Ev(evHBound), Ev(mId), Ev(3), Ev(iid);
        *out = this;
        AddRef();
        return true;
    }
    uint32_t GetClassID() override { return 0x12345678; }
};

uint32_t __fastcall HShapeAddRef(HShape *s, void *) { return ++s->mRefs; }
uint32_t __fastcall HShapeRelease(HShape *s, void *) { return --s->mRefs; }
uint32_t __fastcall HShapeBindMat(HShape *s, void *, const char *mat, const char *sub)
{
    Ev(evHShape), Ev(s->mId), Ev(34), LogText(mat), LogText(sub);
    return 1;
}
uint32_t __fastcall HShapeAddRG(HShape *s, void *, const char *grp, const char *sub)
{
    Ev(evHShape), Ev(s->mId), Ev(36), LogText(grp), LogText(sub);
    return 1;
}
uint32_t __fastcall HShapeSetRGMask(HShape *s, void *, uint32_t mask, const char *sub)
{
    Ev(evHShape), Ev(s->mId), Ev(37), Ev(mask), LogText(sub);
    return 1;
}
uint32_t __fastcall HShapeRemoveRG(HShape *s, void *, const char *grp, const char *sub)
{
    Ev(evHShape), Ev(s->mId), Ev(38), LogText(grp), LogText(sub);
    return 1;
}
uint32_t __fastcall HShapeSetWord(HShape *s, void *, uint32_t word, const char *sub)
{
    Ev(evHShape), Ev(s->mId), Ev(40), Ev(word), LogText(sub);
    return 1;
}
uint32_t __fastcall HShapeAddPart(HShape *s, void *, cIGZUnknown *obj, int32_t lod)
{
    Ev(evHShape), Ev(s->mId), Ev(41), Ev(obj ? reinterpret_cast<HGeom *>(obj)->mId : 0u), Ev(uint32_t(lod));
    ++s->mPartCount;
    return 1;
}
uint32_t __fastcall HShapeFirstPart2(HShape *s, void *)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s->mFirstPart));
}
void *__fastcall HShapeGetRenderInfo(HShape *s, void *, nGZSceneGraph::cShapeLodInfo *out)
{
    std::memset(out, 0, sizeof(*out));
    out->mTransformCount = s->mTransformCount;
    out->mPartCount = s->mPartCount;
    out->mPartBounds = s->mPartBoundsPtr;
    return out;
}
uint32_t __fastcall HShapeMatNameOf(HShape *s, void *, const char *sub)
{
    for (const auto &kv : s->mMaterials) {
        if (kv.first == sub) return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(kv.second.c_str()));
    }
    static const char kEmpty[] = "";
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(kEmpty));
}

uint32_t __fastcall HGeomAddRef(HGeom *g, void *) { return ++g->mRefs; }
uint32_t __fastcall HGeomRelease(HGeom *g, void *) { return --g->mRefs; }
nGZSceneGraph::cGeometrySubsetRange *__fastcall HGeomGetSubsets(HGeom *g, void *,
                                                                nGZSceneGraph::cGeometrySubsetRange *out)
{
    auto *cur = new HStringIter();
    cur->mItems = &g->mSubsets;
    cur->mIdx = 0;
    auto *beg = new HStringIter();
    beg->mItems = &g->mSubsets;
    beg->mIdx = 0;
    auto *end = new HStringIter();
    end->mItems = &g->mSubsets;
    end->mIdx = g->mSubsets.size();
    out->mCursor = cur;
    out->mBegin = beg;
    out->mEnd = end;
    return out;
}

uint32_t __fastcall HShapeRefAddRef(HShapeRef *r, void *) { return ++r->mRefs; }
uint32_t __fastcall HShapeRefRelease(HShapeRef *r, void *) { return --r->mRefs; }
void *__fastcall HShapeRefGetParent(HShapeRef *r, void *) { return r->mParent; }
void __fastcall HShapeRefAddChild(HShapeRef *r, void *, cICompositionTreeNode *c)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(45), Ev(c ? reinterpret_cast<HShapeRef *>(c)->mId : 0u);
    r->mChildren.push_back(c);
}
void __fastcall HShapeRefRemoveChild(HShapeRef *r, void *, cICompositionTreeNode *c)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(46), Ev(c ? 1u : 0u);
    auto it = std::find(r->mChildren.begin(), r->mChildren.end(), c);
    if (it != r->mChildren.end()) {
        r->mChildren.erase(it);
        if (c) static_cast<cIGZUnknown *>(c)->Release();
    }
}
void __fastcall HShapeRefAddLayer(HShapeRef *r, void *, const char *name)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(77), LogText(name);
}
void __fastcall HShapeRefSetFlags(HShapeRef *r, void *, uint16_t flags)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(91), Ev(flags);
}
nGZSceneGraph::cShapeRange *__fastcall HShapeRefGetShapes(HShapeRef *r, void *, nGZSceneGraph::cShapeRange *out)
{
    out->mFirst = r->mShapes.empty() ? nullptr : r->mShapes.data();
    out->mCurrent = out->mFirst;
    out->mEnd = out->mFirst ? out->mFirst + r->mShapes.size() : nullptr;
    return out;
}
void __fastcall HShapeRefAddShape(HShapeRef *r, void *, nGZSceneGraph::cIShape *sh)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(94), Ev(sh ? reinterpret_cast<HShape *>(sh)->mId : 0u);
    r->mShapes.push_back(sh);
}
void __fastcall HShapeRefRemoveShape(HShapeRef *r, void *, nGZSceneGraph::cIShape *sh)
{
    Ev(evHShapeRef), Ev(r->mId), Ev(95), Ev(sh ? reinterpret_cast<HShape *>(sh)->mId : 0u);
    auto it = std::find(r->mShapes.begin(), r->mShapes.end(), sh);
    if (it != r->mShapes.end()) r->mShapes.erase(it);
}
uint32_t __fastcall HShapeRefShapeCount(HShapeRef *r, void *) { return static_cast<uint32_t>(r->mShapes.size()); }
bool __fastcall HShapeRefHasShape(HShapeRef *r, void *, nGZSceneGraph::cIShape *sh)
{
    return std::find(r->mShapes.begin(), r->mShapes.end(), sh) != r->mShapes.end();
}

const void *gHShapeVt[64]{};
const void *gHGeomVt[50]{};
const void *gHShapeRefVt[104]{};

void InitHVtables()
{
    gHShapeVt[1] = reinterpret_cast<const void *>(&HShapeAddRef);
    gHShapeVt[2] = reinterpret_cast<const void *>(&HShapeRelease);
    gHShapeVt[34] = reinterpret_cast<const void *>(&HShapeBindMat);
    gHShapeVt[36] = reinterpret_cast<const void *>(&HShapeAddRG);
    gHShapeVt[37] = reinterpret_cast<const void *>(&HShapeSetRGMask);
    gHShapeVt[38] = reinterpret_cast<const void *>(&HShapeRemoveRG);
    gHShapeVt[40] = reinterpret_cast<const void *>(&HShapeSetWord);
    gHShapeVt[41] = reinterpret_cast<const void *>(&HShapeAddPart);
    gHShapeVt[50] = reinterpret_cast<const void *>(&HShapeFirstPart2);
    gHShapeVt[52] = reinterpret_cast<const void *>(&HShapeGetRenderInfo);
    gHShapeVt[53] = reinterpret_cast<const void *>(&HShapeMatNameOf);

    gHGeomVt[1] = reinterpret_cast<const void *>(&HGeomAddRef);
    gHGeomVt[2] = reinterpret_cast<const void *>(&HGeomRelease);
    gHGeomVt[42] = reinterpret_cast<const void *>(&HGeomGetSubsets);

    gHShapeRefVt[1] = reinterpret_cast<const void *>(&HShapeRefAddRef);
    gHShapeRefVt[2] = reinterpret_cast<const void *>(&HShapeRefRelease);
    gHShapeRefVt[34] = reinterpret_cast<const void *>(&HShapeRefGetParent);
    gHShapeRefVt[45] = reinterpret_cast<const void *>(&HShapeRefAddChild);
    gHShapeRefVt[46] = reinterpret_cast<const void *>(&HShapeRefRemoveChild);
    gHShapeRefVt[77] = reinterpret_cast<const void *>(&HShapeRefAddLayer);
    gHShapeRefVt[91] = reinterpret_cast<const void *>(&HShapeRefSetFlags);
    gHShapeRefVt[93] = reinterpret_cast<const void *>(&HShapeRefGetShapes);
    gHShapeRefVt[94] = reinterpret_cast<const void *>(&HShapeRefAddShape);
    gHShapeRefVt[95] = reinterpret_cast<const void *>(&HShapeRefRemoveShape);
    gHShapeRefVt[98] = reinterpret_cast<const void *>(&HShapeRefShapeCount);
    gHShapeRefVt[99] = reinterpret_cast<const void *>(&HShapeRefHasShape);
}

class HFenceNode final : public cIFenceGeometryNode {
public:
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    HGeom *mGeom = nullptr;
    HShape *mFindShapeResult = nullptr;
    GeometrySubsetNames mSubsets;
    bool mListResult = false;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Ev(evHFence), Ev(mId), Ev(0), Ev(iid);
        if (iid == cIGeometryNode::kIid && mGeom) {
            *out = mGeom;
            ++mGeom->mRefs;
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    void UnidentifiedSlot3() override { Ev(evHFence), Ev(mId), Ev(3); }
    void UpdateChangedVertices() override { Ev(evHFence), Ev(mId), Ev(4); }
    void UpdateChangedIndices() override { Ev(evHFence), Ev(mId), Ev(5); }
    bool AddSegment(const FloorEdge *s, const int32_t *st, bool now) override
    {
        Ev(evHFence), Ev(mId), Ev(6), LogEdge(s), Ev(uint32_t(*st)), Ev(now);
        return true;
    }
    void RemoveSegment(const FloorEdge *s, bool now) override { Ev(evHFence), Ev(mId), Ev(7), LogEdge(s), Ev(now); }
    bool BuildPost(const uint32_t *id, const LayerVertex *p, bool sec) override
    {
        Ev(evHFence), Ev(mId), Ev(8), Ev(*id), LogVert(p), Ev(sec);
        return true;
    }
    void UnbuildPost(const LayerVertex *p) override { Ev(evHFence), Ev(mId), Ev(9), LogVert(p); }
    void ChangeSegment(const FloorEdge *s, const int32_t *st) override
    {
        Ev(evHFence), Ev(mId), Ev(10), LogEdge(s), Ev(uint32_t(*st));
    }
    void SetPostValue(const uint32_t *v, const LayerVertex *p) override
    {
        Ev(evHFence), Ev(mId), Ev(11), Ev(*v), LogVert(p);
    }
    bool AddSecondSegment(const FloorEdge *s, const int32_t *st) override
    {
        Ev(evHFence), Ev(mId), Ev(12), LogEdge(s), Ev(uint32_t(*st));
        return true;
    }
    void RemoveSecondSegment(const FloorEdge *s) override { Ev(evHFence), Ev(mId), Ev(13), LogEdge(s); }
    bool ShowSegment(const FloorEdge *s, int32_t) override
    {
        Ev(evHFence), Ev(mId), Ev(14), LogEdge(s);
        return true;
    }
    void HideSegment(const FloorEdge *s) override { Ev(evHFence), Ev(mId), Ev(15), LogEdge(s); }
    bool ShowPost(const LayerVertex *p, int32_t) override
    {
        Ev(evHFence), Ev(mId), Ev(16), LogVert(p);
        return true;
    }
    void HidePost(const LayerVertex *p) override { Ev(evHFence), Ev(mId), Ev(17), LogVert(p); }
    void SetDetailLevel(uint32_t level) override { Ev(evHFence), Ev(mId), Ev(18), Ev(level); }
    void ClearChanged() override { Ev(evHFence), Ev(mId), Ev(19); }
    bool ListSubsetNames(const FloorEdge *s, const uint32_t *id, GeometrySubsetNames *out) override
    {
        Ev(evHFence), Ev(mId), Ev(20), LogEdge(s), Ev(*id);
        if (!mListResult) return false;
        for (const auto &e : mSubsets) out->push_back(e);
        return true;
    }
    bool HasPost(const LayerVertex *) const override { return false; }
    void FindFenceShape(uint32_t id, bool first, bool second, cIGZUnknown **out) override
    {
        Ev(evHFence), Ev(mId), Ev(22), Ev(id), Ev(first), Ev(second);
        if (mFindShapeResult) {
            ++mFindShapeResult->mRefs;
            *out = reinterpret_cast<cIGZUnknown *>(mFindShapeResult);
        } else {
            *out = nullptr;
        }
    }
    void MarkChanged(const char *name) override { Ev(evHFence), Ev(mId), Ev(23), LogText(name); }
};

// ---- Helpers for CacheCatalogFenceHeights (0x309f00) & CacheProductFenceHeight (0x3074e0) ----

class FakeProductBase : public virtual cIGZUnknown,
                        public virtual cIProductMaterial,
                        public virtual cIProductIdentity<uint32_t>,
                        public virtual cIWallPartEntry {
public:
    uint32_t mPartKey = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void SetSideValues(uint32_t, uint32_t, uint32_t) override {}
    void UnidentifiedMaterialSlot1() override {}
    void UnidentifiedMaterialSlot2() override {}
    void UnidentifiedMaterialSlot3() override {}
    void UnidentifiedMaterialSlot4() override {}
    void UnidentifiedMaterialSlot5() override {}
    void UnidentifiedMaterialSlot6() override {}
    void SetKindOneFlag(uint32_t) override {}
    void UnidentifiedMaterialSlot8() override {}
    void SetMaterialValue(uint32_t) override {}
    void UnidentifiedMaterialSlot10() override {}
    void UnidentifiedMaterialSlot11() override {}
    void UnidentifiedMaterialSlot12() override {}
    void NoteNamedMaterial() override {}
    void UnidentifiedMaterialSlot14() override {}
    void SetObjectSortValue(uint32_t) override {}
    void SetFireplaceValue(uint32_t) override {}
    void UnidentifiedMaterialSlot17() override {}
    void UnidentifiedMaterialSlot18() override {}
    void UnidentifiedMaterialSlot19() override {}
    int32_t SortKey() override { return 0; }
    float ScoreScale() override { return 0; }
    float ScoreBase() override { return 0; }
    void UnidentifiedMaterialSlot23() override {}
    void UnidentifiedMaterialSlot24() override {}
    void UnidentifiedMaterialSlot25() override {}
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; }
    void UnidentifiedMaterialSlot27() override {}
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    void UnidentifiedMaterialSlot30() override {}
    const char *GetMaterialName() override { return ""; }
    void UnidentifiedMaterialSlot32() override {}
    void UnidentifiedMaterialSlot33() override {}
    bool GetResource(uint32_t *) override { return false; }
    void SetId(uint32_t) override {}
    void SetDefaultKey(uint32_t) override {}
    uint32_t GetKey() override { return mPartKey; }
    uint32_t GetDefaultKey() override { return 0; }
    bool HasOwnDefault() override { return false; }
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    void UnidentifiedSlot6() override {}
    void UnidentifiedSlot7() override {}
    void UnidentifiedSlot8() override {}
    void UnidentifiedSlot9() override {}
    void UnidentifiedSlot10() override {}
    void UnidentifiedSlot11() override {}
    void UnidentifiedSlot12() override {}
    void UnidentifiedSlot13() override {}
    void UnidentifiedSlot14() override {}
    void UnidentifiedSlot15() override {}
    void UnidentifiedSlot16() override {}
    void UnidentifiedSlot17() override {}
    void SetSide(uint32_t) override {}
    void UnidentifiedSlot19() override {}
    void UnidentifiedSlot20() override {}
    void UnidentifiedSlot21() override {}
    void CreatePart(uint32_t, void **) override {}
    uint32_t PartKey() override { return mPartKey; }
    int32_t Kind() override { return 1; }
    uint8_t UnidentifiedQueryA() override { return 0; }
    uint8_t UnidentifiedQueryB() override { return 0; }
    uint8_t UnidentifiedQueryC() override { return 0; }
    uint8_t UnidentifiedQueryD() override { return 0; }
    uint8_t UnidentifiedQueryE() override { return 0; }
    void UnidentifiedSlot30() override {}
    void UnidentifiedSlot31() override {}
    int32_t GraphRole() override { return 0; }
    void UnidentifiedSlot33() override {}
    void UnidentifiedSlot34() override {}
    uint8_t IsSolid() override { return 0; }
    uint8_t DividesRoomKind2() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
    uint8_t DividesRoomKind0() override { return 0; }
    void UnidentifiedSlot39() override {}
    uint8_t UsesRoleGraphs() override { return 0; }
};

#pragma warning(push)
#pragma warning(disable : 4250)
class FakeFenceProduct : public cIFenceFace, public FakeProductBase {
public:
    const char *mPost = nullptr;
    const char *mRail = nullptr;
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void AdoptHalfWall(void *) override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    const char *RailModelName() override { return mRail; }
    const char *DiagRailModelName() override { return nullptr; }
    const char *Name() override { return mPost; }
    uint32_t Resource() override { return 0; }
    uint8_t HasNoSunHeight() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
};

class FakeFenceArchProduct : public cIFenceArchFace, public FakeProductBase {
public:
    const char *mArchPost = nullptr;
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    const char *CenterModelName() override { return nullptr; }
    const char *EastModelName() override { return nullptr; }
    const char *WestModelName() override { return nullptr; }
    const char *ArchPostModelName() override { return mArchPost; }
};

class FakeWallFace {
public:
    virtual void WallSlot0() {}
};

class FakeHalfWallProduct : public FakeProductBase, public virtual FakeWallFace, public virtual cIFenceFace {
public:
    const char *mPost = nullptr;
    const char *mRail = nullptr;
    virtual void HalfWallSlot0() {}
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void AdoptHalfWall(void *) override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    const char *RailModelName() override { return mRail; }
    const char *DiagRailModelName() override { return nullptr; }
    const char *Name() override { return mPost; }
    uint32_t Resource() override { return 0; }
    uint8_t HasNoSunHeight() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
};
#pragma warning(pop)

// Vector3 iterator for LinkedVectors3 stand-in in CacheProductFenceHeight
struct HVec3Iter : nGZSceneGraph::cIGeometryIterator<nGZSceneGraph::cGeometryVector<3>> {
    uint32_t mRefs = 1;
    const std::vector<nGZCompGeom::Vec3> *mPts = nullptr;
    size_t mIdx = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        if (--mRefs == 0) {
            delete this;
            return 0;
        }
        return mRefs;
    }
    cIGeometryIterator *Clone() override
    {
        auto *c = new HVec3Iter();
        c->mPts = mPts;
        c->mIdx = mIdx;
        return c;
    }
    bool IsEqual(const cIGeometryIterator *other) override
    {
        return mIdx == static_cast<const HVec3Iter *>(other)->mIdx;
    }
    nGZSceneGraph::cGeometryVector<3> Get() override
    {
        nGZSceneGraph::cGeometryVector<3> r;
        r.v[0] = (*mPts)[mIdx].x;
        r.v[1] = (*mPts)[mIdx].y;
        r.v[2] = (*mPts)[mIdx].z;
        return r;
    }
    void Next() override { ++mIdx; }
    void Previous() override { --mIdx; }
    void Advance(int32_t n) override { mIdx += n; }
    nGZSceneGraph::cGeometryVector<3> At(int32_t i) override
    {
        nGZSceneGraph::cGeometryVector<3> r;
        r.v[0] = (*mPts)[i].x;
        r.v[1] = (*mPts)[i].y;
        r.v[2] = (*mPts)[i].z;
        return r;
    }
};

// Shared helper test state
struct HState {
    bool onDeck = false;
    bool weatherPresent = true;
    uint32_t precipKind = 0;
    uint32_t precipIntensity = 0;
    int32_t panelMode = 0;
    bool isOutside = true;
    bool hasUnnamedVert = false;
    uint32_t bestPostId = 102;
    uint8_t queryDResult = 0;
    bool hasFloorMgr = true;
    uint32_t linkageCount = 2;
    std::vector<nGZCompGeom::Vec3> linkagePts[2];
    bool findShapeFirst = true;
    bool findShapeSecond = true;
    bool fillContainerOk = true;
    std::vector<FakeFenceProduct> fences;
    std::vector<FakeFenceArchProduct> arches;
    std::vector<FakeHalfWallProduct> halfWalls;
    HShapeRef refPool[16]{};
    HShape shapePool[32]{};
    HGeom geomPool[32]{};
    HFenceNode fencePool[32]{};
    unsigned nextRef = 0, nextShape = 0, nextGeom = 0, nextFence = 0;
} gH;

void ResetHState()
{
    InitHVtables();
    gH.nextRef = gH.nextShape = gH.nextGeom = gH.nextFence = 0;
    for (unsigned i = 0; i < 16; ++i) {
        gH.refPool[i].vptr = gHShapeRefVt;
        gH.refPool[i].mId = i + 1;
        gH.refPool[i].mRefs = 0;
        gH.refPool[i].mParent = nullptr;
        gH.refPool[i].mShapes.clear();
        gH.refPool[i].mChildren.clear();
    }
    for (unsigned i = 0; i < 32; ++i) {
        gH.shapePool[i].vptr = gHShapeVt;
        gH.shapePool[i].mId = i + 1;
        gH.shapePool[i].mRefs = 0;
        gH.shapePool[i].mPartCount = 0;
        gH.shapePool[i].mTransformCount = 0;
        gH.shapePool[i].mBoundSlot = nullptr;
        gH.shapePool[i].mPartBoundsPtr = nullptr;
        gH.shapePool[i].mFirstPart = nullptr;
        gH.shapePool[i].mMaterials.clear();
        gH.geomPool[i].vptr = gHGeomVt;
        gH.geomPool[i].mId = i + 1;
        gH.geomPool[i].mRefs = 0;
        gH.geomPool[i].mSubsets.clear();
        gH.fencePool[i].mId = i + 1;
        gH.fencePool[i].mRefs = 0;
        gH.fencePool[i].mGeom = &gH.geomPool[i];
        gH.fencePool[i].mFindShapeResult = nullptr;
        GeometrySubsetNames{}.swap(gH.fencePool[i].mSubsets);
        gH.fencePool[i].mListResult = false;
    }
}

// Clear gH (in particular HFenceNode::mSubsets, whose cRZStrings live in the GameAllocator) before lotfx::Scope
// tears the allocator down at the end of a DIFF_TEST.
struct HStateGuard {
    ~HStateGuard() { ResetHState(); }
};

// Stand-ins for external verified helpers where needed
float *__cdecl StandWithGroundHeight(float *out, const float *in)
{
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[0] * 0.25f + in[1] * 0.5f + 1.0f;
    return out;
}
bool __cdecl StandOnDeck(const float *) { return gH.onDeck; }
void __cdecl StandSetFlagInTree(cICompositionTreeNode *node, uint32_t bit, uint32_t val)
{
    Ev(evHFlagTree), Ev(node ? reinterpret_cast<HShapeRef *>(node)->mId : 0u), Ev(bit), Ev(val);
}

// Minimal typed fakes for OutsideSupport, WeatherInfo, FloorManager, GeometryDataContainer, DummyShape
struct HOutsideFake {
    const void *const *vptr = nullptr;
};
struct HWeatherFake {
    const void *const *vptr = nullptr;
    uint32_t mRefs = 1;
};
struct HFloorMgrFake {
    const void *const *vptr = nullptr;
};
struct HContainerFake {
    const void *const *vptr = nullptr;
    uint32_t mRefs = 1;
};
struct HDummyShapeFake {
    const void *const *vptr = nullptr;
    uint32_t mRefs = 1;
};

bool __fastcall HOutsideIsOutsideAtFn(HOutsideFake *, void *, const nTSWorld::WorldPoint *pt)
{
    Ev(evHPart), Ev(9), Ev(Bits(pt->x)), Ev(Bits(pt->y)), Ev(uint32_t(pt->level));
    return gH.isOutside;
}
uint32_t __fastcall HWeatherAddRef(HWeatherFake *w, void *) { return ++w->mRefs; }
uint32_t __fastcall HWeatherRelease(HWeatherFake *w, void *) { return --w->mRefs; }
uint32_t __fastcall HWeatherPrecipIntensityFn(HWeatherFake *, void *) { return gH.precipIntensity; }
uint32_t __fastcall HWeatherPrecipKindFn(HWeatherFake *, void *) { return gH.precipKind; }
void __fastcall HFloorRefreshTileFn(HFloorMgrFake *, void *, const nTSWorld::WorldTile *t, void *obj)
{
    Ev(evHFloor), Ev(14), Ev(uint32_t(t->x)), Ev(uint32_t(t->y)), Ev(uint32_t(t->level)), Ev(uint8_t(t->segments)),
        Ev(obj ? 1u : 0u);
}
uint32_t __fastcall HContainerAddRef(HContainerFake *c, void *) { return ++c->mRefs; }
uint32_t __fastcall HContainerRelease(HContainerFake *c, void *) { return --c->mRefs; }
uint32_t __fastcall HContainerCountLinkagesFn(HContainerFake *, void *) { return gH.linkageCount; }
uint32_t __fastcall HDummyShapeAddRef(HDummyShapeFake *s, void *) { return ++s->mRefs; }
uint32_t __fastcall HDummyShapeRelease(HDummyShapeFake *s, void *) { return --s->mRefs; }

const void *gHOutsideVt[16]{};
const void *gHWeatherVt[40]{};
const void *gHFloorVt[20]{};
const void *gHContainerVt[48]{};
const void *gHDummyShapeVt[8]{};
HOutsideFake gHOutside{};
HWeatherFake gHWeather{};
HFloorMgrFake gHFloorMgr{};
HContainerFake gHContainer{};
HDummyShapeFake gHDummyShape{};

uint32_t HClassObject(Obj *self, uint32_t *a)
{
    if (a[0] == kShapeRefClass) {
        HShapeRef &r = gH.refPool[gH.nextRef++];
        r.mRefs = 1;
        *At<void *>(a[2]) = &r;
        Ev(evHShapeRef), Ev(100), Ev(r.mId);
        return 1;
    }
    if (a[0] == kShapeClass) {
        HShape &s = gH.shapePool[gH.nextShape++];
        s.mRefs = 1;
        *At<void *>(a[2]) = &s;
        Ev(evHShape), Ev(100), Ev(s.mId);
        return 1;
    }
    if (a[0] == kFenceGeoClass) {
        HFenceNode &f = gH.fencePool[gH.nextFence++];
        f.mRefs = 1;
        *At<void *>(a[2]) = &f;
        Ev(evHFence), Ev(100), Ev(f.mId);
        return 1;
    }
    return ClassObject(self, a);
}

uint32_t HSceneAddChildNode(Obj *, uint32_t *a)
{
    auto *parent = At<HShapeRef>(a[0]);
    auto *child = At<void>(a[1]);
    Ev(evHScene), Ev(11), Ev(parent ? parent->mId : 0u), Ev(child ? 1u : 0u);
    if (parent && child) {
        static_cast<cIGZUnknown *>(child)->AddRef();
        parent->mChildren.push_back(child);
    }
    return 1;
}

uint32_t HWorldGetOutside(Obj *, uint32_t *) { return P(&gHOutside); }
uint32_t HGlobalsWeather(Obj *, uint32_t *) { return gH.weatherPresent ? P(&gHWeather) : 0u; }
uint32_t HToolbarPanelMode(Obj *, uint32_t *) { return uint32_t(gH.panelMode); }

uint32_t HPartHasUnnamedVert(Obj *, uint32_t *a)
{
    Ev(evHPart), Ev(69), LogVert(At<LayerVertex>(a[0]));
    return gH.hasUnnamedVert ? 1u : 0u;
}
uint32_t HPartBestPost(Obj *, uint32_t *a)
{
    Ev(evHPart), Ev(63), LogVert(At<LayerVertex>(a[0]));
    return gH.bestPostId;
}
uint32_t HPartSetRegion(Obj *, uint32_t *a)
{
    const auto *r = At<nTSWorld::PartitionRegion>(a[1]);
    Ev(evHPart), Ev(39), Ev(a[0]), Ev(Bits(r->minX)), Ev(Bits(r->minY)), Ev(Bits(r->unused)), Ev(Bits(r->maxX)),
        Ev(Bits(r->maxY)), Ev(Bits(r->height)), Ev(a[2] & 0xff);
    return 0;
}

uint32_t HCatFenceCount(Obj *, uint32_t *) { return uint32_t(gH.fences.size()); }
uint32_t HCatFenceAt(Obj *, uint32_t *a) { return P(&gH.fences[a[0]]); }
uint32_t HCatHalfWallCount(Obj *, uint32_t *) { return uint32_t(gH.halfWalls.size()); }
uint32_t HCatHalfWallAt(Obj *, uint32_t *a) { return P(&gH.halfWalls[a[0]]); }
uint32_t HCatArchCount(Obj *, uint32_t *) { return uint32_t(gH.arches.size()); }
uint32_t HCatArchAt(Obj *, uint32_t *a) { return P(&gH.arches[a[0]]); }

uint32_t HSgFindShape(Obj *, uint32_t *a)
{
    const char *name = At<const char>(a[0]);
    LogText(name);
    const bool isFallback = std::strstr(name, "_fence") != nullptr;
    const bool ok = isFallback ? gH.findShapeSecond : gH.findShapeFirst;
    if (ok) {
        ++gHDummyShape.mRefs;
        *At<void *>(a[1]) = &gHDummyShape;
        return 1;
    }
    *At<void *>(a[1]) = nullptr;
    return 0;
}
uint32_t HSgGetFloorMgr(Obj *, uint32_t *) { return gH.hasFloorMgr ? P(&gHFloorMgr) : 0u; }

bool __cdecl StandFillGeomContainer(cICompositionTreeNode *, void *out)
{
    if (gH.fillContainerOk) {
        ++gHContainer.mRefs;
        *static_cast<void **>(out) = &gHContainer;
        return true;
    }
    *static_cast<void **>(out) = nullptr;
    return false;
}
uint32_t __cdecl StandFindLinkedElem(nGZSceneGraph::cIGeometryDataContainer *, uint32_t linkage, uint32_t usage,
                                     uint32_t, uint32_t)
{
    Ev(evHSgSys), Ev(linkage), Ev(usage);
    return (linkage < 2 && !gH.linkagePts[linkage].empty()) ? linkage : 0xffffffffu;
}
nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<3>> *__cdecl StandLinkedVec3(
    nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<3>> *out, nGZSceneGraph::cIGeometryDataContainer *,
    uint32_t linkage, uint32_t)
{
    auto *cur = new HVec3Iter();
    cur->mPts = &gH.linkagePts[linkage];
    cur->mIdx = 0;
    auto *beg = new HVec3Iter();
    beg->mPts = &gH.linkagePts[linkage];
    beg->mIdx = 0;
    auto *end = new HVec3Iter();
    end->mPts = &gH.linkagePts[linkage];
    end->mIdx = gH.linkagePts[linkage].size();
    out->mCurrent = cur;
    out->mBegin = beg;
    out->mEnd = end;
    return out;
}

class QueryDWallPart : public FakeWallPartEntry {
public:
    explicit QueryDWallPart(int32_t k) : FakeWallPartEntry(k) {}
    uint8_t UnidentifiedQueryD() override { return gH.queryDResult; }
};
QueryDWallPart gQPart1(1), gQPart3(3);

uint32_t HCatalogFindWallPart(Obj *self, uint32_t *a)
{
    if (a[0] == 201) return P(&gQPart1);
    if (a[0] == 203) return P(&gQPart3);
    return CatalogFindWallPart(self, a);
}

struct HWorldFake {
    const void *const *vptr = nullptr;
    uint32_t mRefs = 1;
};
uint32_t __fastcall HWorldAddRef(HWorldFake *w, void *) { return ++w->mRefs; }
uint32_t __fastcall HWorldRelease(HWorldFake *w, void *) { return --w->mRefs; }
void *__fastcall HWorldGetPartitionsFn(HWorldFake *, void *) { return &F(kPartFake); }
bool __fastcall HWorldIsInsideFn(HWorldFake *, void *, const nTSWorld::WorldTile *t)
{
    return t->x >= gWorld.minX && t->x < gWorld.maxX && t->y >= gWorld.minY && t->y < gWorld.maxY;
}
int32_t __fastcall HWorldGetMinLevelFn(HWorldFake *, void *) { return gWorld.minLevel; }
int32_t __fastcall HWorldGetMaxLevelFn(HWorldFake *, void *) { return gWorld.maxLevel; }
int32_t __fastcall HWorldGetLevelCountFn(HWorldFake *, void *) { return gWorld.maxLevel - gWorld.minLevel + 1; }
void *__fastcall HWorldGetOutsideFn(HWorldFake *, void *) { return &gHOutside; }

const void *gHWorldVt[104]{};
HWorldFake gHWorld{};

void SetupHFixture(svcfx::Globals &cells)
{
    gHWorldVt[1] = reinterpret_cast<const void *>(&HWorldAddRef);
    gHWorldVt[2] = reinterpret_cast<const void *>(&HWorldRelease);
    gHWorldVt[39] = reinterpret_cast<const void *>(&HWorldGetPartitionsFn);
    gHWorldVt[71] = reinterpret_cast<const void *>(&HWorldIsInsideFn);
    gHWorldVt[88] = reinterpret_cast<const void *>(&HWorldGetMinLevelFn);
    gHWorldVt[89] = reinterpret_cast<const void *>(&HWorldGetMaxLevelFn);
    gHWorldVt[90] = reinterpret_cast<const void *>(&HWorldGetLevelCountFn);
    gHWorldVt[100] = reinterpret_cast<const void *>(&HWorldGetOutsideFn);
    gHWorld.vptr = gHWorldVt;
    gHWorld.mRefs = 1;

    gHOutsideVt[9] = reinterpret_cast<const void *>(&HOutsideIsOutsideAtFn);
    gHOutside.vptr = gHOutsideVt;
    gHWeatherVt[1] = reinterpret_cast<const void *>(&HWeatherAddRef);
    gHWeatherVt[2] = reinterpret_cast<const void *>(&HWeatherRelease);
    gHWeatherVt[29] = reinterpret_cast<const void *>(&HWeatherPrecipIntensityFn);
    gHWeatherVt[31] = reinterpret_cast<const void *>(&HWeatherPrecipKindFn);
    gHWeather.vptr = gHWeatherVt;
    gHWeather.mRefs = 1;
    gHFloorVt[14] = reinterpret_cast<const void *>(&HFloorRefreshTileFn);
    gHFloorMgr.vptr = gHFloorVt;
    gHContainerVt[1] = reinterpret_cast<const void *>(&HContainerAddRef);
    gHContainerVt[2] = reinterpret_cast<const void *>(&HContainerRelease);
    gHContainerVt[39] = reinterpret_cast<const void *>(&HContainerCountLinkagesFn);
    gHContainer.vptr = gHContainerVt;
    gHContainer.mRefs = 1;
    gHDummyShapeVt[1] = reinterpret_cast<const void *>(&HDummyShapeAddRef);
    gHDummyShapeVt[2] = reinterpret_cast<const void *>(&HDummyShapeRelease);
    gHDummyShape.vptr = gHDummyShapeVt;
    gHDummyShape.mRefs = 1;

    SetupFixture(cells);
    lotfx::ProvideService(0x9a353ce8, lotfx::kStateService);
    cells.SetWord(kWorldDbCell, P(&gHWorld));
    cells.SetWord(kWorldDbCell2, P(&gHWorld));
    cells.SetWord(kSgSystemCell, P(&F(lotfx::kStateService)));

    F(lotfx::kFramework).Set(3, "ddp", 0, &HClassObject);
    F(lotfx::kSceneManager).Set(11, "xx", 0, &HSceneAddChildNode);
    F(lotfx::kApp).Set(33, 0, 0, &HGlobalsWeather);
    F(lotfx::kCatalog).Set(19, "d", 0, &HCatalogFindWallPart);
    F(lotfx::kCatalog).Set(24, 0, 0, &HCatFenceCount);
    F(lotfx::kCatalog).Set(25, "d", 0, &HCatFenceAt);
    F(lotfx::kCatalog).Set(29, 0, 0, &HCatHalfWallCount);
    F(lotfx::kCatalog).Set(30, "d", 0, &HCatHalfWallAt);
    F(lotfx::kCatalog).Set(32, 0, 0, &HCatArchCount);
    F(lotfx::kCatalog).Set(33, "d", 0, &HCatArchAt);

    F(kToolbar).Set(23, 0, 0, &HToolbarPanelMode);
    F(kPartFake).Set(39, "dxd", 0, &HPartSetRegion);
    F(kPartFake).Set(63, "x", 0, &HPartBestPost);
    F(kPartFake).Set(69, "x", 0, &HPartHasUnnamedVert);
    F(lotfx::kStateService).Set(24, "xp", 0, &HSgFindShape);
    F(lotfx::kStateService).Set(38, 0, 0, &HSgGetFloorMgr);
}

} // namespace helpers_test

// 1. nTSSG::cFenceDataExtension: lifetime, 4 vtables on construct & destroy, QI on all 3 faces, GetData/SetData,
//    AsExtension, Clone, IsKindOf, IsPersistent, GetTypeName.
DIFF_TEST(FenceDataExtension_All, 0x304de0)
{
    // Also reached: 0x308b70 (QueryInterface), 0x308b60 (+60 QI thunk), 0x308bb7 (+24 QI thunk),
    // 0x30a2d0 / 0x30a2c6 (IsKindOf), 0x307950 / 0x307946 (GetTypeName), 0x307c20 (GetData), 0x309690 (SetData),
    // 0x2a56a0 (AsExtension), 0x6c6b0 (Clone), 0x147480 (IsPersistent).
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;
    Blob a, b;

    for (int side = 0; side < 2; ++side) {
        const bool ours = side == 1;
        const vtpair::Side vtSide = ours ? vtpair::Side::Ours : vtpair::Side::Original;
        Blob &out = ours ? b : a;

        // Build an extension: ours with operator new; original via CreateExtension's inline constructor (verified below)
        // or by invoking the original's deleting destructor / virtual slots on a freshly built original object.
        // We build a real instance on each side through CreateExtension!
        svcfx::Globals cells;
        gWorld = WorldState{};
        gWorld.minLevel = 0;
        gWorld.maxLevel = 1;
        helpers_test::ResetHState();
        helpers_test::SetupHFixture(cells);

        shape::StandIn sWgh{0x7dddc0u, &worldmath::WithGroundHeight, &helpers_test::StandWithGroundHeight};
        shape::StandIn sDeck{0x7e2050u, &worldheights::SegmentOnDeckFoundation, &helpers_test::StandOnDeck};

        cFenceManager *mgr = ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
        mgr->mLevels.resize(2);
        mgr->mLevels[0].mFenceRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[0]);
        mgr->mLevels[0].mHalfWallRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[1]);
        mgr->mLevels[0].mFences[0] = &helpers_test::gH.fencePool[0];

        helpers_test::HBound bound{};
        bound.mId = 7;
        helpers_test::gH.shapePool[0].mBoundSlot = reinterpret_cast<nGZCompGeom::cIBound *>(&bound);
        helpers_test::gH.shapePool[0].mPartBoundsPtr = &helpers_test::gH.shapePool[0].mBoundSlot;
        helpers_test::gH.fencePool[0].mFindShapeResult = &helpers_test::gH.shapePool[0];

        FloorEdge seg{{{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}}};
        uint32_t wid = 101;
        if (ours) {
            mgr->CreateExtension(&wid, &seg);
        } else {
            ctx.Original<void(__fastcall *)(cFenceManager *, void *, const uint32_t *, const FloorEdge *)>(0x305b60)(
                mgr, nullptr, &wid, &seg);
        }

        // Extract the constructed cFenceDataExtension from mExtensions
        auto it = mgr->mExtensions.find(seg);
        out.push_back(it != mgr->mExtensions.end() ? 1u : 0u);
        nTSSG::cIFenceDataExtension *face24 = it->second.Get();
        auto *extBase = reinterpret_cast<uint8_t *>(face24) - 0x18;

        // Verify all 4 vtables on construct
        out.push_back(vtpair::IsTableOf(shape::VTableAt(extBase, 0), vtSide, kFenceExtVTable0) ? 1u : 0u);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(extBase, 12), vtSide, kFenceExtVTable12) ? 1u : 0u);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(extBase, 24), vtSide, kFenceExtVTable24) ? 1u : 0u);
        out.push_back(vtpair::IsTableOf(shape::VTableAt(extBase, 60), vtSide, kFenceExtVTable60) ? 1u : 0u);

        // Face +24: AsExtension, GetData, SetData
        nGZSceneGraph::cIExtension *face60 = face24->AsExtension();
        out.push_back(reinterpret_cast<uint8_t *>(face60) == extBase + 0x3c ? 1u : 0u);
        FloorEdge gotSeg{};
        auto *gotNode = face24->GetData(&gotSeg);
        out.push_back(gotNode != nullptr ? 1u : 0u);
        out.push_back(Bits(gotSeg.point[0].x));
        out.push_back(Bits(gotSeg.point[0].y));
        out.push_back(uint32_t(gotSeg.point[0].level));
        out.push_back(Bits(gotSeg.point[1].x));
        out.push_back(Bits(gotSeg.point[1].y));
        out.push_back(uint32_t(gotSeg.point[1].level));

        FloorEdge seg2{{{3.5f, 4.5f, 1}, {5.5f, 6.5f, 1}}};
        face24->SetData(seg2, reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&helpers_test::gH.refPool[2]));
        FloorEdge gotSeg2{};
        auto *gotNode2 = face24->GetData(&gotSeg2);
        out.push_back(gotNode2 == reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&helpers_test::gH.refPool[2])
                          ? 1u
                          : 0u);
        out.push_back(Bits(gotSeg2.point[0].x));
        out.push_back(Bits(gotSeg2.point[1].y));
        out.push_back(uint32_t(gotSeg2.point[1].level));
        // Restore original node so cleanup works
        face24->SetData(seg, gotNode);

        // QueryInterface on +12, +24, +60
        auto *face12 = reinterpret_cast<cIGZUnknown *>(extBase + 0x0c);
        for (cIGZUnknown *f : {face12, static_cast<cIGZUnknown *>(face24), static_cast<cIGZUnknown *>(face60)}) {
            void *p = nullptr;
            out.push_back(f->QueryInterface(nTSSG::cIFenceDataExtension::kIid, &p) ? 1u : 0u);
            out.push_back(p == face24 ? 1u : 0u);
            if (p) static_cast<cIGZUnknown *>(p)->Release();

            p = nullptr;
            out.push_back(f->QueryInterface(1, &p) ? 1u : 0u);
            out.push_back(p != nullptr ? 1u : 0u);
            if (p) static_cast<cIGZUnknown *>(p)->Release();

            p = nullptr;
            out.push_back(f->QueryInterface(nGZSceneGraph::cExtension::kIidReferent, &p) ? 1u : 0u);
            out.push_back(p == face12 ? 1u : 0u);
            if (p) static_cast<cIGZUnknown *>(p)->Release();

            p = reinterpret_cast<void *>(0xdeadbeef);
            out.push_back(f->QueryInterface(0x12345678, &p) ? 1u : 0u);
            out.push_back(f->QueryInterface(nTSSG::cIFenceDataExtension::kIid, nullptr) ? 1u : 0u);
        }

        // cIExtension slots: Clone (15), IsKindOf (23), IsPersistent (24), GetTypeName (25)
        out.push_back(face60->Clone() == nullptr ? 1u : 0u);
        out.push_back(face60->IsKindOf(nTSSG::cIFenceDataExtension::kIid) ? 1u : 0u);
        out.push_back(face60->IsKindOf(nGZSceneGraph::cExtension::kIidReferent) ? 1u : 0u);
        out.push_back(face60->IsKindOf(0x99999999) ? 1u : 0u);
        out.push_back(face60->IsPersistent() ? 1u : 0u);
        const char *tn = face60->GetTypeName();
        out.push_back(tn && std::strcmp(tn, "fencedata") == 0 ? 1u : 0u);

        // Test deleting destructor (flags = 1) via Release-to-zero after removing from node & map
        // Detach shear node's extension list and erase map entry so only our local ref holds it.
        face24->AddRef();
        gotNode->RemoveExtension(face60);
        mgr->mExtensions.clear();
        {
            difftest::FreeRecorder frees;
            out.push_back(face24->Release());
            frees.Stop();
            out.push_back(frees.Freed(extBase) ? 1u : 0u);
        }

        // Release the shear node from its parent shape-ref
        mgr->mLevels[0].mFenceRef->RemoveChild(static_cast<cICompositionTreeNode *>(gotNode));

        // Second instance: verify non-deleting destructor (flags = 0) restores base vtables without freeing
        if (ours) {
            mgr->CreateExtension(&wid, &seg);
        } else {
            ctx.Original<void(__fastcall *)(cFenceManager *, void *, const uint32_t *, const FloorEdge *)>(0x305b60)(
                mgr, nullptr, &wid, &seg);
        }
        auto it2 = mgr->mExtensions.find(seg);
        nTSSG::cIFenceDataExtension *face24b = it2->second.Get();
        auto *extBase2 = reinterpret_cast<uint8_t *>(face24b) - 0x18;
        FloorEdge tmp2{};
        auto *gotNode2b = face24b->GetData(&tmp2);
        face24b->AddRef();
        gotNode2b->RemoveExtension(face24b->AsExtension());
        mgr->mExtensions.clear();
        {
            using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
            DelDtorFn delDtor = nullptr;
            std::memcpy(&delDtor, shape::VTableAt(extBase2, 0), sizeof(delDtor));
            difftest::FreeRecorder frees;
            delDtor(extBase2, 0);
            frees.Stop();
            out.push_back(frees.Freed(extBase2) ? 1u : 0u);
            // After ~cFenceDataExtension (flags=0), cExtension's vtables are at +0/+12/+60 and +24 retains 0xdb7964
            out.push_back(vtpair::IsTableOf(shape::VTableAt(extBase2, 24), vtSide, kFenceExtVTable24) ? 1u : 0u);
            ::operator delete(extBase2, nTSSG::cFenceDataExtension::kSize);
        }
        mgr->mLevels[0].mFenceRef->RemoveChild(static_cast<cICompositionTreeNode *>(gotNode2b));

        mgr->mLevels[0].mFenceRef = nullptr;
        mgr->mLevels[0].mHalfWallRef = nullptr;
        mgr->mLevels[0].mFences[0] = nullptr;
        mgr->AddRef();
        mgr->Release();
    }

    svcfx::Same(ctx, a, b, "fence_data_extension", 0);
}

// 2. CreateLevelGeometry (0x3062a0): with and without SceneManager, varying mSectorSize.
DIFF_TEST(FenceManager_CreateLevelGeometry, 0x3062a0)
{
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;
    shape::StandIn sFlag{0xaeac50u, &nGZSceneGraph::SetFlagInTree, &helpers_test::StandSetFlagInTree};

    for (uint32_t seed = 0; seed < 4; ++seed) {
        Blob a, b;
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            Blob &out = ours ? b : a;
            svcfx::Globals cells;
            gWorld = WorldState{};
            gWorld.minLevel = -1;
            gWorld.maxLevel = 1;
            helpers_test::ResetHState();
            helpers_test::SetupHFixture(cells);
            if ((seed & 1) != 0) {
                // Force GetCachedSceneManager() to return null by having TSSGSystem::GetSceneManager return 0
                cells.SetWord(kSceneMgrCell, 0);
                F(lotfx::kStateService).Set(33, 0, uint32_t(0));
            }

            cFenceManager *mgr =
                ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
            mgr->mSectorSize = 2 + (seed % 3);
            mgr->mMinLevel = gWorld.minLevel;
            mgr->mLevels.resize(3);
            mgr->mLevelNodes.resize(3);
            for (int i = 0; i < 3; ++i) {
                mgr->mLevelNodes[i] = reinterpret_cast<cICompositionTreeNode *>(&helpers_test::gH.refPool[10 + i]);
                // Dirty all 4 flag arrays before CreateLevelGeometry to verify it clears every one
                for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                    mgr->mLevels[i].mNeedRebuild[k] = true;
                    mgr->mLevels[i].mNeedVertices[k] = true;
                    mgr->mLevels[i].mNeedIndices[k] = true;
                    mgr->mLevels[i].mIndicesUpdated[k] = true;
                }
            }

            const int32_t targetLevel = (seed < 2) ? 0 : 1;
            if (ours) {
                mgr->CreateLevelGeometry(targetLevel);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, int32_t)>(0x3062a0)(mgr, nullptr, targetLevel);
            }

            const cFenceManager::Level &lvl = mgr->mLevels[targetLevel - gWorld.minLevel];
            out.push_back(lvl.mFenceRef ? reinterpret_cast<helpers_test::HShapeRef *>(lvl.mFenceRef.Get())->mId : 0u);
            out.push_back(lvl.mHalfWallRef ? reinterpret_cast<helpers_test::HShapeRef *>(lvl.mHalfWallRef.Get())->mId
                                           : 0u);
            for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                out.push_back(lvl.mFences[k] ? static_cast<helpers_test::HFenceNode *>(lvl.mFences[k].Get())->mId : 0u);
                out.push_back(lvl.mGeometry[k] ? reinterpret_cast<helpers_test::HGeom *>(lvl.mGeometry[k].Get())->mId
                                               : 0u);
                out.push_back(lvl.mShapes[k] ? reinterpret_cast<helpers_test::HShape *>(lvl.mShapes[k].Get())->mId
                                             : 0u);
                out.push_back(uint32_t(lvl.mNeedRebuild[k]) | (uint32_t(lvl.mNeedVertices[k]) << 1) |
                              (uint32_t(lvl.mNeedIndices[k]) << 2) | (uint32_t(lvl.mIndicesUpdated[k]) << 3));
            }
            mgr->mLevels.clear();
            mgr->mLevelNodes.clear();
            mgr->AddRef();
            mgr->Release();
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, a, b, "create_level_geometry", seed)) break;
    }
}

// 3. ComputeFenceTransform (0x30a2f0), CreateExtension (0x305b60), RemoveExtension (0x309290).
DIFF_TEST(FenceManager_Extensions, 0x305b60)
{
    // Also reached: ComputeFenceTransform 0x30a2f0, RemoveExtension 0x309290.
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;
    shape::StandIn sWgh{0x7dddc0u, &worldmath::WithGroundHeight, &helpers_test::StandWithGroundHeight};
    shape::StandIn sDeck{0x7e2050u, &worldheights::SegmentOnDeckFoundation, &helpers_test::StandOnDeck};

    // Part A: ComputeFenceTransform across orthogonal & diagonal segments, with/without deck foundation
    const FloorEdge kSegs[] = {
        {{{0.0f, 0.0f, 0}, {1.0f, 0.0f, 0}}},
        {{{1.0f, 2.0f, 0}, {1.0f, 3.0f, 0}}},
        {{{2.0f, 1.0f, 1}, {3.0f, 2.0f, 1}}},
        {{{3.0f, 2.0f, 0}, {2.0f, 1.0f, 0}}},
    };
    for (uint32_t i = 0; i < 8; ++i) {
        helpers_test::gH.onDeck = (i & 1) != 0;
        const FloorEdge &seg = kSegs[i >> 1];
        float tA[3]{}, rA[4]{}, tB[3]{}, rB[4]{};
        const float shA =
            ctx.Original<float(__cdecl *)(const FloorEdge *, float *, float *)>(0x30a2f0)(&seg, tA, rA);
        const float shB = cFenceManager::ComputeFenceTransform(&seg, tB, rB);
        // Narrowing (0x30a4b3, docs/lane/test/floats.md): original computes 0.0f * sin(angle/2) yielding -0.0f when sin < 0;
        // normalize signed zero to +0.0f for quaternion components.
        auto normZ = [](float f) { return Bits(f == 0.0f ? 0.0f : f); };
        Blob a{Bits(tA[0]), Bits(tA[1]), Bits(tA[2]), normZ(rA[0]), normZ(rA[1]), Bits(rA[2]), Bits(rA[3]), Bits(shA)};
        Blob b{Bits(tB[0]), Bits(tB[1]), Bits(tB[2]), normZ(rB[0]), normZ(rB[1]), Bits(rB[2]), Bits(rB[3]), Bits(shB)};
        if (!svcfx::Same(ctx, a, b, "compute_fence_transform", i)) return;
    }

    // Part B: CreateExtension + RemoveExtension across all guard branches & kind 1 / kind 3 / orthogonal / diagonal
    for (uint32_t mode = 0; mode < 8; ++mode) {
        Blob a, b;
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            Blob &out = ours ? b : a;
            svcfx::Globals cells;
            gWorld = WorldState{};
            gWorld.minLevel = 0;
            gWorld.maxLevel = 1;
            helpers_test::ResetHState();
            helpers_test::SetupHFixture(cells);
            helpers_test::gH.onDeck = (mode & 1) != 0;

            cFenceManager *mgr =
                ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
            mgr->mLevels.resize(2);
            mgr->mLevels[0].mFenceRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[0]);
            mgr->mLevels[0].mHalfWallRef =
                reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[1]);
            mgr->mLevels[0].mFences[0] = &helpers_test::gH.fencePool[0];

            helpers_test::HBound bound{};
            bound.mId = 11;
            bound.mAcceptQI = (mode != 4);
            helpers_test::HShape &sh = helpers_test::gH.shapePool[0];
            sh.mTransformCount = (mode == 2) ? 1u : 0u;
            sh.mBoundSlot = (mode == 3) ? nullptr : reinterpret_cast<nGZCompGeom::cIBound *>(&bound);
            sh.mPartBoundsPtr = (mode == 5) ? nullptr : &sh.mBoundSlot;
            helpers_test::gH.fencePool[0].mFindShapeResult = (mode == 1) ? nullptr : &sh;

            FloorEdge seg = (mode == 6) ? FloorEdge{{{1.0f, 1.0f, 0}, {2.0f, 2.0f, 0}}}
                                        : FloorEdge{{{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}}};
            uint32_t wid = (mode == 7) ? 103u : 101u;
            if (ours) {
                mgr->CreateExtension(&wid, &seg);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const uint32_t *, const FloorEdge *)>(
                    0x305b60)(mgr, nullptr, &wid, &seg);
            }

            out.push_back(uint32_t(mgr->mExtensions.size()));
            // Test RemoveExtension on miss, then on hit
            FloorEdge miss{{{8.0f, 8.0f, 0}, {9.0f, 8.0f, 0}}};
            bool remMiss = ours ? mgr->RemoveExtension(&miss, wid)
                                : ctx.Original<bool(__fastcall *)(cFenceManager *, void *, const FloorEdge *, uint32_t)>(
                                      0x309290)(mgr, nullptr, &miss, wid);
            out.push_back(remMiss ? 1u : 0u);

            // Capture created shear node pointer before removing so we can release our ref cleanly
            nGZSceneGraph::cIObjectGraphNode *createdNode = nullptr;
            if (!mgr->mExtensions.empty()) {
                FloorEdge tmp{};
                createdNode = mgr->mExtensions.begin()->second->GetData(&tmp);
                if (mode == 0) {
                    // Also test RemoveExtension when GetData returns nullptr
                    mgr->mExtensions.begin()->second->SetData(seg, nullptr);
                    bool remNull =
                        ours ? mgr->RemoveExtension(&seg, wid)
                             : ctx.Original<bool(__fastcall *)(cFenceManager *, void *, const FloorEdge *, uint32_t)>(
                                   0x309290)(mgr, nullptr, &seg, wid);
                    out.push_back(remNull ? 1u : 0u);
                    mgr->mExtensions.begin()->second->SetData(seg, createdNode);
                }
            }

            bool remHit = ours ? mgr->RemoveExtension(&seg, wid)
                               : ctx.Original<bool(__fastcall *)(cFenceManager *, void *, const FloorEdge *, uint32_t)>(
                                     0x309290)(mgr, nullptr, &seg, wid);
            out.push_back(remHit ? 1u : 0u);
            out.push_back(uint32_t(mgr->mExtensions.size()));

            mgr->mLevels.clear();
            mgr->AddRef();
            mgr->Release();
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, a, b, "extensions", mode)) break;
    }
}

// 4. BindSegmentMaterials (0x307e10), UpdateWeatherLight (0x30b470), UpdateSegmentWeatherLight (0x30a680).
DIFF_TEST(FenceManager_MaterialsAndWeather, 0x307e10)
{
    // Also reached: UpdateWeatherLight 0x30b470, UpdateSegmentWeatherLight 0x30a680.
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;
    shape::StandIn sWgh{0x7dddc0u, &worldmath::WithGroundHeight, &helpers_test::StandWithGroundHeight};

    for (uint32_t seed = 0; seed < 12; ++seed) {
        Blob a, b;
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            Blob &out = ours ? b : a;
            svcfx::Globals cells;
            gWorld = WorldState{};
            gWorld.minLevel = 0;
            gWorld.maxLevel = 1;
            helpers_test::ResetHState();
            helpers_test::SetupHFixture(cells);

            cFenceManager *mgr =
                ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
            mgr->mLevels.resize(2);
            for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                mgr->mLevels[0].mFences[k] = &helpers_test::gH.fencePool[k];
                mgr->mLevels[0].mGeometry[k] = reinterpret_cast<cIGeometryNode *>(&helpers_test::gH.geomPool[k]);
                mgr->mLevels[0].mShapes[k] = reinterpret_cast<cIShape *>(&helpers_test::gH.shapePool[k]);
                helpers_test::gH.shapePool[k].mPartCount = (seed & 1) ? 0u : 1u;
                helpers_test::gH.fencePool[k].mListResult = true;
                const uint32_t kinds[] = {1u, 0x100u, 0x1000u, 0x10000u};
                for (uint32_t j = 0; j < 4; ++j) {
                    GeometrySubsetName sn;
                    sn.mName.assign(j == 0 ? "sub_a" : (j == 1 ? "sub_b" : (j == 2 ? "sub_c" : "sub_d")));
                    sn.mMaterial.assign("fence_mat_x");
                    sn.mValue = kinds[j];
                    helpers_test::gH.fencePool[k].mSubsets.push_back(sn);
                }
            }
            // Also test empty ListSubsetNames on bucket 5 on odd seeds
            if ((seed & 2) != 0) helpers_test::gH.fencePool[5].mListResult = false;

            FloorEdge seg{{{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}}};
            const uint32_t ids[] = {101u, 102u, 103u};
            uint32_t wid = ids[seed % 3];
            if (ours) {
                mgr->BindSegmentMaterials(&seg, &wid);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const FloorEdge *, const uint32_t *)>(
                    0x307e10)(mgr, nullptr, &seg, &wid);
            }

            // Now drive UpdateWeatherLight (which calls UpdateSegmentWeatherLight)
            WallSegment ws1{{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}};
            WallSegment wsOob{{1.0f, 2.0f, 5}, {2.0f, 2.0f, 5}};
            WallSegment ws2{{0.0f, 0.0f, 0}, {1.0f, 0.0f, 0}};
            gWorld.walls.push_back({ws1, 101u, true, 0, 1});
            gWorld.walls.push_back({wsOob, 103u, true, 0, 1}); // out-of-range level guard in 0x30a680
            gWorld.walls.push_back({ws2, 100u, true, 0, 1});   // non-fence skipped
            gWorld.unnamed.push_back({ws2, 102u});
            gWorld.unnamed.push_back({ws1, 100u});

            helpers_test::gH.panelMode = (seed == 0) ? 3 : ((seed == 1) ? 4 : 0);
            helpers_test::gH.weatherPresent = (seed != 2);
            helpers_test::gH.precipKind = (seed == 3) ? 0u : 1u;
            helpers_test::gH.precipIntensity = (seed == 4) ? 0u : 2u;
            helpers_test::gH.isOutside = (seed & 1) != 0;
            mgr->mWeatherLit = (seed >= 8);
            if (seed == 6) mgr->mLevels[0].mFences[5] = nullptr; // null fence node branch in 0x30a680

            if (ours) {
                mgr->UpdateWeatherLight();
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *)>(0x30b470)(mgr, nullptr);
            }
            out.push_back(mgr->mWeatherLit ? 1u : 0u);

            mgr->mLevels.clear();
            mgr->AddRef();
            mgr->Release();
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, a, b, "materials_and_weather", seed)) break;
    }
}

// 5. UpdateLevelCutaway (0x309d30), SetCutawayMaterials (0x304e50), IsDirectChild (0x308a00).
DIFF_TEST(FenceManager_Cutaway, 0x309d30)
{
    // Also reached: SetCutawayMaterials 0x304e50, IsDirectChild 0x308a00.
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;

    for (uint32_t mode = 0; mode < 8; ++mode) {
        Blob a, b;
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            Blob &out = ours ? b : a;
            svcfx::Globals cells;
            gWorld = WorldState{};
            gWorld.minLevel = 0;
            gWorld.maxLevel = 1;
            helpers_test::ResetHState();
            helpers_test::SetupHFixture(cells);

            cFenceManager *mgr =
                ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
            mgr->mLevels.resize(2);

            helpers_test::HShapeRef &fenceRef = helpers_test::gH.refPool[0];
            helpers_test::HShapeRef &halfRef = helpers_test::gH.refPool[1];
            halfRef.mParent = (mode & 2) ? &fenceRef : nullptr;
            if (mode != 6) {
                mgr->mLevels[0].mFenceRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&fenceRef);
            }
            if (mode != 7) {
                mgr->mLevels[0].mHalfWallRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&halfRef);
            }

            const int shapeCount = (mode == 2 || mode == 3) ? 7 : cFenceManager::kBucketCount;
            for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                helpers_test::HShape &sh = helpers_test::gH.shapePool[k];
                helpers_test::HGeom &gm = helpers_test::gH.geomPool[k];
                mgr->mLevels[0].mShapes[k] = reinterpret_cast<cIShape *>(&sh);
                if (k == 0) {
                    sh.mFirstPart = nullptr; // null geometry branch
                } else if (k == 1) {
                    sh.mFirstPart = &gm;
                    gm.mSubsets = {
                        "plain_subset",
                        "fence_ToggleWalls_a",
                        "fence_togglewalls_long_name_exceeding_sso_buffer",
                        "fence_togglewalls_other",
                    };
                    sh.mMaterials = {
                        {"fence_ToggleWalls_a", "wood_wallsup"},
                        {"fence_togglewalls_long_name_exceeding_sso_buffer", "very_long_material_prefix_WallsDown"},
                        {"fence_togglewalls_other", "no_matching_suffix"},
                    };
                }
                if (k < shapeCount) {
                    fenceRef.mShapes.push_back(reinterpret_cast<cIShape *>(&sh));
                }
            }

            const int32_t level = (mode == 4) ? -1 : ((mode == 5) ? 2 : 0);
            const bool show = (mode & 1) != 0;
            if (ours) {
                mgr->UpdateLevelCutaway(level, show);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, int32_t, bool)>(0x309d30)(mgr, nullptr, level,
                                                                                                   show);
            }

            out.push_back(uint32_t(fenceRef.mShapes.size()));
            out.push_back(uint32_t(fenceRef.mChildren.size()));
            mgr->mLevels.clear();
            mgr->AddRef();
            mgr->Release();
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, a, b, "cutaway", mode)) break;
    }
}

// 6. UpdatePost (0x30aea0), UpdatePairPost (0x30ac20), UpdateSegment (0x30b160), OnElevationChanged (0x308c70),
//    UpdatePostElevation (0x30b050), UpdateSegmentElevation (0x30b2e0), HasFenceWallAtPost (0x3079d0),
//    HasUnnamedWallAtPost (0x307970), CacheCatalogFenceHeights (0x309f00), CacheProductFenceHeight (0x3074e0),
//    RefreshPostFloor (0x308db0).
DIFF_TEST(FenceManager_IncrementalAndCatalog, 0x30aea0)
{
    // Also reached: 0x30ac20, 0x30b160, 0x308c70, 0x30b050, 0x30b2e0, 0x3079d0, 0x307970, 0x309f00, 0x3074e0, 0x308db0.
    lotfx::Scope scope;
    helpers_test::HStateGuard hGuard;
    shape::StandIn sFill{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &helpers_test::StandFillGeomContainer};
    shape::StandIn sFind{0xaedfa0u, &nGZSceneGraph::FindLinkedElementPosition, &helpers_test::StandFindLinkedElem};
    shape::StandIn sVec3{0xaee9f0u, &nGZSceneGraph::LinkedVectors3, &helpers_test::StandLinkedVec3};
    shape::StandIn sWgh{0x7dddc0u, &worldmath::WithGroundHeight, &helpers_test::StandWithGroundHeight};
    shape::StandIn sDeck{0x7e2050u, &worldheights::SegmentOnDeckFoundation, &helpers_test::StandOnDeck};

    for (uint32_t seed = 0; seed < 12; ++seed) {
        Blob a, b;
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            Blob &out = ours ? b : a;
            svcfx::Globals cells;
            gWorld = WorldState{};
            gWorld.minLevel = 0;
            gWorld.maxLevel = 2;
            helpers_test::ResetHState();
            helpers_test::SetupHFixture(cells);

            cFenceManager *mgr =
                ours ? cFenceManager::Create() : ctx.Original<cFenceManager *(__cdecl *)()>(0x307bb0)();
            mgr->mLevels.resize(3);
            for (int lv = 0; lv < 3; ++lv) {
                mgr->mLevels[lv].mFenceRef =
                    reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[lv * 2]);
                mgr->mLevels[lv].mHalfWallRef =
                    reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&helpers_test::gH.refPool[lv * 2 + 1]);
                for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                    mgr->mLevels[lv].mFences[k] = &helpers_test::gH.fencePool[k];
                    mgr->mLevels[lv].mGeometry[k] = reinterpret_cast<cIGeometryNode *>(&helpers_test::gH.geomPool[k]);
                    mgr->mLevels[lv].mShapes[k] = reinterpret_cast<cIShape *>(&helpers_test::gH.shapePool[k]);
                }
            }

            LayerVertex post{1.0f, 1.0f, 0};
            LayerVertex destA{2.0f, 1.0f, 0};
            LayerVertex destB{1.0f, 2.0f, 0};
            gWorld.graphHasVertex = (seed != 0);
            gWorld.graphOrigin.mPos = post;
            gWorld.graphDestA.mPos = destA;
            gWorld.graphDestB.mPos = destB;
            gWorld.graphEdgeA.mDest = &gWorld.graphDestA;
            gWorld.graphEdgeB.mDest = &gWorld.graphDestB;
            gWorld.graphEdgeA.mNext = &gWorld.graphEdgeB;
            gWorld.graphEdgeB.mNext = &gWorld.graphEdgeA;
            gWorld.graphOrigin.mFirst = &gWorld.graphEdgeA;
            gWorld.graphEdgeAId = (seed == 1) ? 100u : ((seed & 1) ? 203u : 201u);
            gWorld.graphEdgeBId = (seed == 2) ? 100u : 201u;
            gWorld.walls.push_back({{post, destA}, gWorld.graphEdgeAId, true, 0, 1});
            gWorld.unnamed.push_back({{post, destA}, 102u});
            if (seed != 3) {
                gWorld.posts.push_back({post, (seed & 2) ? 203u : 201u});
            }
            helpers_test::gH.hasUnnamedVert = (seed == 1 || seed == 4);
            helpers_test::gH.bestPostId = (seed & 1) ? 102u : 201u;
            helpers_test::gH.queryDResult = (seed == 5) ? 1u : 0u;

            // UpdatePost (which calls HasFenceWallAtPost, HasUnnamedWallAtPost, UpdatePairPost)
            const int32_t explicitBucket = (seed & 4) ? 5 : -1;
            if (ours) {
                mgr->UpdatePost(&post, explicitBucket);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const LayerVertex *, int32_t)>(0x30aea0)(
                    mgr, nullptr, &post, explicitBucket);
            }

            // Direct UpdatePairPost when HasPost is false (exercises BestPostFor + graph 6 + UnnamedWallId)
            if (ours) {
                mgr->UpdatePairPost(&post);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const LayerVertex *)>(0x30ac20)(mgr, nullptr,
                                                                                                         &post);
            }

            // UpdateSegment (kind 1/3 and kind 0)
            FloorEdge seg{{{post.x, post.y, post.level}, {destA.x, destA.y, destA.level}}};
            if (ours) {
                mgr->UpdateSegment(&seg);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const FloorEdge *)>(0x30b160)(mgr, nullptr,
                                                                                                       &seg);
            }

            // OnElevationChanged (calls UpdatePostElevation + UpdateSegmentElevation -> RemoveExtension/CreateExtension)
            if (ours) {
                mgr->OnElevationChanged(&post);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const LayerVertex *)>(0x308c70)(mgr, nullptr,
                                                                                                         &post);
            }

            // CacheCatalogFenceHeights + CacheProductFenceHeight
            helpers_test::gH.fences.clear();
            helpers_test::gH.arches.clear();
            helpers_test::gH.halfWalls.clear();
            helpers_test::FakeFenceProduct fp1, fp2, fp3;
            fp1.mPartKey = 501;
            fp1.mPost = "woodPost";
            fp1.mRail = "woodRail";
            fp2.mPartKey = 502;
            fp2.mPost = "";
            fp2.mRail = "ironRail";
            fp3.mPartKey = 503;
            fp3.mPost = nullptr;
            fp3.mRail = "";
            helpers_test::gH.fences = {fp1, fp2, fp3};

            helpers_test::FakeFenceArchProduct ap1, ap2;
            ap1.mPartKey = 601;
            ap1.mArchPost = "archPost";
            ap2.mPartKey = 602;
            ap2.mArchPost = nullptr;
            helpers_test::gH.arches = {ap1, ap2};

            helpers_test::FakeHalfWallProduct hw1, hw2;
            hw1.mPartKey = 701;
            hw1.mPost = "hwPost";
            hw1.mRail = "hwRail";
            hw2.mPartKey = 702;
            hw2.mPost = nullptr;
            hw2.mRail = "hwRailOnly";
            helpers_test::gH.halfWalls = {hw1, hw2};

            helpers_test::gH.findShapeFirst = (seed % 3) == 0;
            helpers_test::gH.findShapeSecond = (seed % 3) != 2;
            helpers_test::gH.fillContainerOk = (seed != 6);
            helpers_test::gH.linkageCount = (seed == 7) ? 0u : 2u;
            helpers_test::gH.linkagePts[0] = (seed == 8)
                                                 ? std::vector<nGZCompGeom::Vec3>{}
                                                 : std::vector<nGZCompGeom::Vec3>{{-0.5f, 0.0f, 0.25f}, {0.5f, 1.0f, 1.5f}};
            helpers_test::gH.linkagePts[1] = {{0.25f, -0.25f, 2.0f}};

            if (ours) {
                cFenceManager::CacheCatalogFenceHeights();
            } else {
                ctx.Original<void(__cdecl *)()>(0x309f00)();
            }

            // RefreshPostFloor (normal, null floorMgr, null sgSys, boundary tile)
            helpers_test::gH.hasFloorMgr = (seed != 9);
            if (seed == 10) cells.SetWord(helpers_test::kSgSystemCell, 0);
            LayerVertex rpost{(seed == 11) ? 0.0f : 2.0f, (seed == 11) ? 0.0f : 2.0f, 0};
            if (ours) {
                mgr->RefreshPostFloor(&rpost);
            } else {
                ctx.Original<void(__fastcall *)(cFenceManager *, void *, const LayerVertex *)>(0x308db0)(mgr, nullptr,
                                                                                                         &rpost);
            }

            // Dump dirty flags + pending materials
            for (int k = 0; k < cFenceManager::kBucketCount; ++k) {
                out.push_back(uint32_t(mgr->mLevels[0].mNeedRebuild[k]) |
                              (uint32_t(mgr->mLevels[0].mNeedVertices[k]) << 1));
            }
            out.push_back(uint32_t(mgr->mPendingMaterials.size()));
            for (const auto &pm : mgr->mPendingMaterials) {
                out.push_back(pm.mWallId);
                out.push_back(Bits(pm.mSegment.point[0].x));
                out.push_back(Bits(pm.mSegment.point[1].x));
            }

            mgr->mLevels.clear();
            mgr->AddRef();
            mgr->Release();
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, a, b, "incremental_and_catalog", seed)) break;
    }
}
