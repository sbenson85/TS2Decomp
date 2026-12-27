#include "world/cPartitionManager.h"
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZMessageServer.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSPersistSystem.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

#include <cmath>
#include <cstring>
#include <new>
#include <set>
#include <vector>

namespace nTSWorld {

static_assert(offsetof(cPartitionManager, mInitialised) == 0x0c && offsetof(cPartitionManager, mMinX) == 0x10);
static_assert(offsetof(cPartitionManager, mMaxX) == 0x1c && offsetof(cPartitionManager, mRegions) == 0x28);
static_assert(offsetof(cPartitionManager, mRooms) == 0x30 && offsetof(cPartitionManager, mGraphs) == 0x3c);
static_assert(offsetof(cPartitionManager, mAdjacency) == 0x6c && offsetof(cPartitionManager, mAdjacencyDirty) == 0x74);
static_assert(offsetof(cPartitionManager, mWallIds) == 0x78 && offsetof(cPartitionManager, mFencePatterns) == 0x8c);
static_assert(sizeof(cPartitionManager) == cPartitionManager::kSize, "cPartitionManager");

namespace {

using worldmath::TileQuadrant;

// The catalog ids the walls graphs treat specially: bare segments (300) and fences (0x12d).
constexpr uint32_t kBareSegmentId = 300;
constexpr uint32_t kFenceId = 0x12d;

// The record instances the manager's own layers are saved under.
constexpr uint32_t kWallIdsInstance = 4;
constexpr uint32_t kLegacyMainGraphInstance = 5; // graph 7's record before it had its own
constexpr uint32_t kLegacyRoleGraphInstance = 7; // graphs 0 and 2 before they had their own
constexpr uint32_t kWallPatternsInstance = 0xd;
constexpr uint32_t kPostsInstance = 0x11;
constexpr uint32_t kUnnamedIdsInstance = 0x12;
constexpr uint32_t kFenceIdsInstance = 0x1d;
constexpr uint32_t kFencePatternsInstance = 0x1e;

constexpr uint32_t kSerializableIid = cWallGraph::kSerializableIid; // the graphs' cIGZSerializable face

// Messages (cRZMessage2Standard types) posted while the world database posts messages.
constexpr uint32_t kMsgWallAdded = 0x0b4cf313;
constexpr uint32_t kMsgWallRemoving = 0xeb4d16d5;
constexpr uint32_t kMsgWallRemoved = 0x2b4cf319;
constexpr uint32_t kMsgPatternChanged = 0x2b4cf31e;
constexpr uint32_t kMsgPostAdded = 0x8b4e14b8;
constexpr uint32_t kMsgPostRemoved = 0x8b4e14c0;
constexpr uint32_t kMsgPostUpdated = 0x0b537176;
constexpr uint32_t kMsgWallsReposted = 0xeb425393;

constexpr WallSegment kNoSegment{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}};
constexpr TileQuadrant kNoQuadrant{-1, -1, 0, 0xff};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

cIWorldDB *WorldDB() { return worldsvc::CachedWorldDB(); }

bool PostsMessages()
{
    cIWorldDB *const db = WorldDB();
    return db && db->PostsMessages();
}

const float *Points(const WallSegment *segment) { return reinterpret_cast<const float *>(segment); }
const float *Point(const LayerVertex *vertex) { return reinterpret_cast<const float *>(vertex); }

LayerVertex VertexAt(cIWallVertex *vertex)
{
    LayerVertex v;
    std::memcpy(&v, vertex->Position(), sizeof v);
    return v;
}

// A wall's two ends, as its first edge runs.
WallSegment EdgeSegment(cIWallEdge *edge) { return {VertexAt(edge->Vertex()), VertexAt(edge->DestVertex())}; }
WallSegment SectionSegment(cIWallSection *section) { return EdgeSegment(section->EdgeAtC(0)); }
WallSegment Reversed(const WallSegment &segment) { return {segment.to, segment.from}; }

// The same segment, ends in the same order, to the graph's tolerance (levels exact, x and y within 32 ulps).
bool SameWay(const WallSegment &a, const WallSegment &b)
{
    return a.from.level == b.from.level && a.to.level == b.to.level && nGZCompGeom::NearlyEqual(a.from.x, b.from.x) &&
           nGZCompGeom::NearlyEqual(a.from.y, b.from.y) && nGZCompGeom::NearlyEqual(a.to.x, b.to.x) &&
           nGZCompGeom::NearlyEqual(a.to.y, b.to.y);
}

// Both of a segment's tile quadrants are inside the lot.
bool SegmentInWorld(const WallSegment *segment, bool bothSides)
{
    TileQuadrant front{}, back{};
    worldrect::SegmentToQuadrants(&front, Points(segment));
    worldrect::ReversedSegmentToQuadrants(&back, Points(segment));
    cIWorldDB *const db = WorldDB();
    if (!db) return false;
    const bool a = db->IsInside(reinterpret_cast<const WorldTile *>(&front));
    const bool b = db->IsInside(reinterpret_cast<const WorldTile *>(&back));
    return bothSides ? a && b : a || b;
}

// A cell's edge as the graphs keep it: the diagonals keep their bit (as kind 2 and 3), the far edges move to the
// neighbour's near edge.
WallSegment CellEdgeSegment(const worlditer::TileCoordBit *edge)
{
    int32_t cell[5] = {edge->x, edge->y, edge->level, int32_t(edge->bit), 0};
    switch (edge->bit) {
    case 0x10: cell[4] = 2; break;
    case 0x20: cell[4] = 3; break;
    case 8: cell[0] = edge->x + 1; cell[3] = 2; break;
    case 4: cell[1] = edge->y + 1; cell[3] = 1; break;
    default: break;
    }
    WallSegment segment = kNoSegment;
    worldrect::CellToSegment(reinterpret_cast<float *>(&segment), cell);
    return segment;
}

bool WallIsRaised(const WallSegment *segment)
{
    return worldheights::SegmentOnDeckFoundation(Points(segment));
}

// ---- message data ----

// The messages' data objects (each a reference-counted object with its own interface id).
template <uint32_t Iid> class cMessageSpec : public cRZUnknown {
public:
    static constexpr uint32_t kIid = Iid;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (!out) return false;
        if (riid == kIid) {
            *out = this;
            AddRef();
            return true;
        }
        return cRZUnknown::QueryInterface(riid, out);
    }
};

class cFencePostSpec : public cMessageSpec<0x4b4bcfd9> {
public:
    cFencePostSpec(uint32_t id, const LayerVertex &vertex) : mId(id), mVertex(vertex) {}
    uint32_t mId;        // +8
    LayerVertex mVertex; // +0xc
};

class cWallRemoveSpec : public cMessageSpec<0x4ab8192e> {
public:
    cWallRemoveSpec(uint32_t id, const WallSegment &segment) : mId(id), mSegment(segment) {}
    uint32_t mId;         // +8
    WallSegment mSegment; // +0xc
};

class cWallAddSpec : public cMessageSpec<0x2ab8190c> {
public:
    cWallAddSpec(uint32_t id, const char *nameA, const char *nameB, const WallSegment &segment)
        : mId(id), mNameA(nameA), mNameB(nameB), mSegment(segment)
    {
    }
    uint32_t mId;         // +8
    const char *mNameA;   // +0xc
    const char *mNameB;   // +0x10
    WallSegment mSegment; // +0x14
};

class cWallPatternSpec : public cMessageSpec<0x4ab81933> {
public:
    cWallPatternSpec(const char *name, const WallSegment &segment, bool fence)
        : mName(name), mSegment(segment), mFence(fence)
    {
    }
    const char *mName;    // +8
    WallSegment mSegment; // +0xc
    bool mFence;          // +0x24
};

static_assert(sizeof(cFencePostSpec) == 0x18 && offsetof(cFencePostSpec, mVertex) == 0xc);
static_assert(sizeof(cWallRemoveSpec) == 0x24 && offsetof(cWallRemoveSpec, mSegment) == 0xc);
static_assert(sizeof(cWallAddSpec) == 0x2c && offsetof(cWallAddSpec, mSegment) == 0x14);
static_assert(offsetof(cWallPatternSpec, mFence) == 0x24);

// One message, sent once or more (a removal goes out before and after under two types).
class Message {
public:
    // The class's own operator new is noexcept (its pool returns null when out of memory), so the checks are live.
    Message() : mMessage(new cRZMessage2Standard)
    {
        if (mMessage) mMessage->AddRef();
    }
    ~Message()
    {
        if (mMessage) mMessage->Release();
    }
    Message(const Message &) = delete;
    Message &operator=(const Message &) = delete;

    void SetData(cIGZUnknown *data)
    {
        if (mMessage) mMessage->SetIGZUnknown(data);
    }
    void Send(uint32_t type)
    {
        if (!mMessage) return;
        mMessage->SetType(type);
        As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(mMessage);
    }
    cRZMessage2Standard *Get() { return mMessage; }

private:
    cRZMessage2Standard *mMessage;
};

// The data object for a message: made, attached and released when the message has its own reference.
template <class Spec, class... Args> void Attach(Message &message, Args &&...args)
{
    Spec *const data = new (std::nothrow) Spec(static_cast<Args &&>(args)...);
    if (data) data->AddRef();
    message.SetData(data);
    if (data) data->Release();
}

template <class Spec, class... Args> void Post(uint32_t type, Args &&...args)
{
    Message message;
    Attach<Spec>(message, static_cast<Args &&>(args)...);
    message.Send(type);
}

void ClearPatterns(cStringMap *map)
{
    map->mUses.clear();
    map->mNames.clear();
}

} // namespace

// ---- lifetime ----

cPartitionManager::cPartitionManager() = default;

cPartitionManager::~cPartitionManager() noexcept = default;

cPartitionManager *__cdecl cPartitionManager::Create() { return new (std::nothrow) cPartitionManager; }

uint32_t __cdecl cPartitionManager::ClassId() { return kClassId; }

cPartitionManager *__fastcall cPartitionManagerAdapters::Construct(void *memory, void *)
{
    return new (memory) cPartitionManager;
}

bool __fastcall cPartitionManagerAdapters::QueryInterface(cPartitionManager *self, void *, uint32_t riid, void **out)
{
    return self->cPartitionManager::QueryInterface(riid, out);
}

void __fastcall cPartitionManagerAdapters::SetBounds(cPartitionManager *self, void *, int32_t minX, int32_t minY,
                                                     int32_t maxX, int32_t maxY)
{
    self->cPartitionManager::SetBounds(minX, minY, maxX, maxY);
}

void __fastcall cPartitionManagerAdapters::SetLevels(cPartitionManager *self, void *, int32_t minLevel, int32_t maxLevel)
{
    self->cPartitionManager::SetLevels(minLevel, maxLevel);
}

bool cPartitionManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kClassId || riid == cIPartitionManager::kIid) {
        *out = static_cast<cIPartitionManager *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

uint32_t cPartitionManager::AddRef() { return cRZUnknown::AddRef(); }

uint32_t cPartitionManager::Release() { return cRZUnknown::Release(); }

int32_t __stdcall cPartitionManager::RoomKindIndex(int32_t kind) { return kind >= 0 && kind < kRoomKinds ? kind : -1; }

uint32_t __stdcall cPartitionManager::RoomResourceType(int32_t kind)
{
    switch (kind) {
    case 0: return 0xb;
    case 1: return 0xa;
    case 2: return 9;
    default: return uint32_t(-1);
    }
}

uint32_t __stdcall cPartitionManager::GraphResourceType(int32_t index)
{
    static constexpr uint32_t kTypes[kGraphCount] = {0x16, 8, 0x17, 0x13, 7, 6, 5, 0x18, 0x19, 0x1a, 0x1c, 0x1f};
    return index >= 0 && index < kGraphCount ? kTypes[index] : uint32_t(-1);
}

bool cPartitionManager::Init()
{
    mWallIds = new (std::nothrow) cWallLayer;
    mUnnamedIds = new (std::nothrow) cWallLayer;
    mFenceIds = new (std::nothrow) cWallLayer;
    for (int32_t i = 0; i < kRoomKinds; ++i) {
        mRooms[i] = nullptr;
        GZCOM()->GetClassObject(cRoomManager::kClassId, cIRoomManager::kIid, mRooms[i].AsPPVoid());
        if (mRooms[i]) mRooms[i]->SetKind(RoomKindIndex(i));
    }
    for (cRZAutoRefCount<cStringMap> *map : {&mWallPatterns, &mFencePatterns}) {
        *map = new (std::nothrow) cStringMap;
        if (*map) {
            (*map)->mAllowZeroId = 1;
            (*map)->mTableKey = 0;
        }
    }
    mPosts = new (std::nothrow) cFencePostLayer;
    mInitialised = true;
    mAdjacencyDirty = true;
    return true;
}

bool cPartitionManager::Shutdown()
{
    mInitialised = false;
    mWallIds = nullptr;
    mUnnamedIds = nullptr;
    mFenceIds = nullptr;
    for (auto &rooms : mRooms) rooms = nullptr;
    for (auto &graph : mGraphs) graph = nullptr;
    mWallPatterns = nullptr;
    mFencePatterns = nullptr;
    mPosts = nullptr;
    return true;
}

bool cPartitionManager::Restart()
{
    mReady = false;
    Shutdown();
    Init();
    return true;
}

void cPartitionManager::CreateGraphs()
{
    for (auto &graph : mGraphs) graph = cWallGraph::Create();
    mGraphs[4]->SetRoomManager(mRooms[0].Get());
    mGraphs[5]->SetRoomManager(mRooms[1].Get());
    mGraphs[6]->SetRoomManager(mRooms[2].Get());
}

void cPartitionManager::Rebuild()
{
    for (auto &rooms : mRooms) rooms->Init(mMinX, mMinY, mMinLevel, mMaxX, mMaxY, mMaxLevel);
    mWallIds->Clear();
    mUnnamedIds->Clear();
    CreateGraphs();
    for (auto &graph : mGraphs) graph->Init(mMinX, mMinY, mMinLevel, mMaxX, mMaxY, mMaxLevel);
    mAdjacencyDirty = true;
}

bool cPartitionManager::Reset()
{
    mReady = false;
    ClearPatterns(mWallPatterns.Get());
    ClearPatterns(mFencePatterns.Get());
    mWallIds->Clear();
    mUnnamedIds->Clear();
    mFenceIds->Clear();
    for (auto &graph : mGraphs) {
        graph->Reset();
        graph->Init(mMinX, mMinY, mMinLevel, mMaxX, mMaxY, mMaxLevel);
    }
    for (auto &rooms : mRooms) rooms->Reset();
    mPosts->Clear();
    mReady = true;
    mAdjacencyDirty = true;
    return true;
}

void cPartitionManager::SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY)
{
    mMinX = minX;
    mMinY = minY;
    mMaxX = maxX;
    mMaxY = maxY;
}

void cPartitionManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    mMinLevel = minLevel;
    mMaxLevel = maxLevel;
}

void cPartitionManager::ShiftLevels(int32_t delta, bool top)
{
    for (auto &graph : mGraphs) graph->ShiftLevels(delta, top);
    for (auto &rooms : mRooms) rooms->ShiftLevels(delta, top);
    mAdjacencyDirty = true;
}

void cPartitionManager::SetLevelCount(int32_t levels)
{
    for (auto &graph : mGraphs) graph->ShiftLevels(levels, true);
    mAdjacencyDirty = true;
}

// ---- saving and loading ----

bool cPartitionManager::Write(void *fileRef)
{
    cITSPersistSystem *const persist = PersistSystem();
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mWallIds.Get()), fileRef, kWallIdsInstance);
    for (int32_t i = 0; i < kGraphCount; ++i) {
        cRZAutoRefCount<cIGZSerializable> graph;
        mGraphs[i]->QueryInterface(kSerializableIid, graph.AsPPVoid());
        persist->WriteResourceToFileRef(graph.Get(), fileRef, GraphResourceType(i));
    }
    for (int32_t i = 0; i < kRoomKinds; ++i) mRooms[i]->Write(fileRef, RoomResourceType(i));
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mWallPatterns.Get()), fileRef, kWallPatternsInstance);
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mFencePatterns.Get()), fileRef,
                                    kFencePatternsInstance);
    LayerVertexList posts;
    PrunePosts(&posts);
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mPosts.Get()), fileRef, kPostsInstance);
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mUnnamedIds.Get()), fileRef, kUnnamedIdsInstance);
    persist->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mFenceIds.Get()), fileRef, kFenceIdsInstance);
    return true;
}

void cPartitionManager::ReadLegacyGraph(int32_t index, void *fileRef)
{
    // Graphs 0 and 2 were once saved as one record of every named wall; each keeps only its own walls from it.
    cRZAutoRefCount<cIGZSerializable> graph;
    mGraphs[index]->QueryInterface(kSerializableIid, graph.AsPPVoid());
    if (PersistSystem()->ReadResourceFromSegment(graph.Get(), fileRef, kLegacyRoleGraphInstance, 0) != 0) return;
    std::vector<WallSegment> others;
    cIWallGraph *const walls = mGraphs[7].Get();
    const uint32_t count = walls->SectionCount();
    for (uint32_t i = 0; i < count; ++i) {
        cIWallSection *const section = walls->SectionAt(i);
        if (!section) continue;
        const uint32_t id = mWallIds->First(section->Id());
        if (index == 0 ? worldcatalog::HasGraphRole2(&id) : worldcatalog::HasGraphRole1(&id))
            others.push_back(SectionSegment(section));
    }
    for (const WallSegment &segment : others) mGraphs[index]->RemoveWall(Points(&segment));
}

bool cPartitionManager::Read(void *fileRef)
{
    mReady = false;
    cITSPersistSystem *const persist = PersistSystem();
    ClearPatterns(mWallPatterns.Get());
    ClearPatterns(mFencePatterns.Get());
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mWallIds.Get()), fileRef, kWallIdsInstance, 0);
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mUnnamedIds.Get()), fileRef, kUnnamedIdsInstance,
                                     0);
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mFenceIds.Get()), fileRef, kFenceIdsInstance, 0);
    bool read[kGraphCount] = {};
    for (int32_t i = 0; i < kGraphCount; ++i) {
        cRZAutoRefCount<cIGZSerializable> graph;
        mGraphs[i]->QueryInterface(kSerializableIid, graph.AsPPVoid());
        read[i] = persist->ReadResourceFromSegment(graph.Get(), fileRef, GraphResourceType(i), 0) == 0;
    }
    if (!read[7] && read[6]) {
        // Older lots kept the main graph under graph 6's present record type.
        cRZAutoRefCount<cIGZSerializable> graph;
        mGraphs[7]->QueryInterface(kSerializableIid, graph.AsPPVoid());
        persist->ReadResourceFromSegment(graph.Get(), fileRef, kLegacyMainGraphInstance, 0);
    }
    if (!read[0]) ReadLegacyGraph(0, fileRef);
    if (!read[2]) ReadLegacyGraph(2, fileRef);
    for (int32_t i = 0; i < kRoomKinds; ++i) mRooms[i]->Read(fileRef, RoomResourceType(i));
    for (auto &graph : mGraphs) graph->CheckRooms(true);
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mWallPatterns.Get()), fileRef,
                                     kWallPatternsInstance, 0);
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mFencePatterns.Get()), fileRef,
                                     kFencePatternsInstance, 0);
    mPosts->Clear();
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mPosts.Get()), fileRef, kPostsInstance, 0);
    mReady = true;
    mAdjacencyDirty = true;
    return true;
}

// ---- filing walls into the graphs ----

void cPartitionManager::AddToPartitions(const WallSegment *segment, uint32_t id)
{
    using namespace worldcatalog;
    const float *const points = Points(segment);
    if (IsKind2(&id))
        mGraphs[3]->AddWall(points);
    else if (id != kBareSegmentId && id != kFenceId)
        mGraphs[7]->AddWall(points);
    if (DividesRoomKind2(&id) && !mGraphs[6]->FindWall(points)) mGraphs[6]->AddWall(points);
    if (!DividesRoomKind1(&id) || IsKind1Or3(&id)) {
        if (FenceDividesRoomKind1(&id)) mGraphs[5]->AddWall(points);
    } else {
        mGraphs[5]->AddWall(points);
    }
    if (DividesRoomKind0(&id) && !mGraphs[4]->FindWall(points)) mGraphs[4]->AddWall(points);
    if (!UsesRoleGraphs(&id)) {
        if (Kind(&id) == 4) mGraphs[9]->AddWall(points);
    } else if (HasGraphRole1(&id)) {
        mGraphs[0]->AddWall(points);
    } else if (HasGraphRole4(&id)) {
        mGraphs[1]->AddWall(points);
    } else if (HasGraphRole2(&id)) {
        mGraphs[2]->AddWall(points);
    } else if (IsKind3(&id)) {
        mGraphs[WallIsRaised(segment) ? 11 : 8]->AddWall(points);
    } else if (IsFenceId(&id)) {
        mGraphs[10]->AddWall(points);
    }
    mAdjacencyDirty = true;
}

void cPartitionManager::RemoveFromPartitions(const WallSegment *segment, uint32_t id)
{
    using namespace worldcatalog;
    const float *const points = Points(segment);
    auto has = [points](cRZAutoRefCount<cIWallGraph> &graph) { return graph->FindWall(points) != nullptr; };
    if (!Exists(&id)) {
        // An id the catalog no longer knows: out of every graph but the fences.
        for (int32_t i = 0; i < kGraphCount; ++i)
            if (i != 10) mGraphs[i]->RemoveWall(points);
        mAdjacencyDirty = true;
        return;
    }
    if (IsKind2(&id))
        mGraphs[3]->RemoveWall(points);
    else if (id != kBareSegmentId && id != kFenceId)
        mGraphs[7]->RemoveWall(points);
    // The shared graphs keep a wall another role still has.
    if (DividesRoomKind2(&id)) {
        if (id == kFenceId) {
            if (!has(mGraphs[0]) && !has(mGraphs[2]) && !has(mGraphs[8]) && !has(mGraphs[11]))
                mGraphs[6]->RemoveWall(points);
        } else if (!has(mGraphs[10])) {
            mGraphs[6]->RemoveWall(points);
        }
    }
    if (DividesRoomKind1(&id)) mGraphs[5]->RemoveWall(points);
    const bool roleGraphs = UsesRoleGraphs(&id) != 0;
    if (DividesRoomKind0(&id)) {
        const bool kept = roleGraphs ? has(mGraphs[9]) : has(mGraphs[0]) || has(mGraphs[2]);
        if (!kept) mGraphs[4]->RemoveWall(points);
    }
    if (!roleGraphs) {
        if (Kind(&id) == 4) mGraphs[9]->RemoveWall(points);
    } else if (HasGraphRole1(&id)) {
        mGraphs[0]->RemoveWall(points);
    } else if (HasGraphRole4(&id)) {
        mGraphs[1]->RemoveWall(points);
    } else if (HasGraphRole2(&id)) {
        mGraphs[2]->RemoveWall(points);
    } else if (IsKind3(&id)) {
        mGraphs[has(mGraphs[11]) ? 11 : 8]->RemoveWall(points);
    } else if (IsFenceId(&id)) {
        mGraphs[10]->RemoveWall(points);
    }
    mAdjacencyDirty = true;
}

// ---- named walls ----

bool cPartitionManager::AddNamedWall(uint32_t id, const WorldName *nameA, const WorldName *nameB,
                                     const WallSegment *segment)
{
    if (!SegmentInWorld(segment, false)) return false;
    AddToPartitions(segment, id);
    // The id must file the wall in graph 7 (not kind 2, the bare or the fence id): the original reads it unchecked.
    cIWallSection *const section = mGraphs[7]->FindWall(Points(segment));
    const int32_t key = section->Id();
    mWallPatterns->AddUse(nameA->text);
    mWallPatterns->AddUse(nameB->text);
    const uint16_t a = mWallPatterns->IdOf(nameA->text);
    const uint16_t b = mWallPatterns->IdOf(nameB->text);
    mWallIds->Set(key, &id);
    mWallIds->SetHalf(key, 0, &a);
    mWallIds->SetHalf(key, 1, &b);
    mAdjacencyDirty = true;
    return true;
}

bool cPartitionManager::AddWall(uint32_t id, const WorldName *nameA, const WorldName *nameB,
                                const WallSegment *segment)
{
    const bool added = AddNamedWall(id, nameA, nameB, segment);
    if (added && PostsMessages()) Post<cWallAddSpec>(kMsgWallAdded, id, nameA->text, nameB->text, *segment);
    return added;
}

cIWallSection *cPartitionManager::FindNamedWall(const WallSegment *segment)
{
    return mGraphs[7]->FindWall(Points(segment));
}

bool cPartitionManager::RemoveWall(const WallSegment *segment)
{
    mAdjacencyDirty = true;
    cIWallSection *const section = FindNamedWall(segment);
    if (!section) return false;
    const uint32_t id = GetWallId(segment);
    const bool posts = PostsMessages();
    Message message;
    if (posts) {
        Attach<cWallRemoveSpec>(message, id, *segment);
        message.Send(kMsgWallRemoving);
    }
    const WallSegment canonical = WallSegmentOf(segment);
    const WallSegment reversed = Reversed(canonical);
    const WorldName nameA = GetWallRecord(&canonical);
    const WorldName nameB = GetWallRecord(&reversed);
    mWallPatterns->RemoveUse(nameA.text);
    mWallPatterns->RemoveUse(nameB.text);
    mWallIds->Erase(section->Id());
    RemoveFromPartitions(&canonical, id);
    if (posts) message.Send(kMsgWallRemoved);
    return true;
}

bool cPartitionManager::WallHasRecord(const WallSegment *segment)
{
    cIWallSection *const section = FindNamedWall(segment);
    return section && mWallIds->Has(section->Id());
}

bool cPartitionManager::HasWallVertex(const LayerVertex *vertex)
{
    return mGraphs[7]->FindVertex(Point(vertex)) != nullptr;
}

cIWallSection *cPartitionManager::WallSectionOnCellEdge(const worlditer::TileCoordBit *edge)
{
    const WallSegment segment = CellEdgeSegment(edge);
    return FindNamedWall(&segment);
}

bool cPartitionManager::WallOnCellEdge(const worlditer::TileCoordBit *edge) { return WallSectionOnCellEdge(edge) != nullptr; }

bool cPartitionManager::HasWallSegment(const WallSegment *segment) { return FindNamedWall(segment) != nullptr; }

bool cPartitionManager::WallOnDiagonal(const worlditer::TileCoord *cell)
{
    const worlditer::TileCoordBit rising{cell->x, cell->y, cell->level, 0x20};
    const worlditer::TileCoordBit falling{cell->x, cell->y, cell->level, 0x10};
    return WallOnCellEdge(&rising) || WallOnCellEdge(&falling);
}

WallSegment cPartitionManager::WallSegmentOf(const WallSegment *segment)
{
    cIWallSection *const section = FindNamedWall(segment);
    return section ? SectionSegment(section) : *segment;
}

uint32_t cPartitionManager::GetWallId(const WallSegment *segment)
{
    if (cIWallSection *const section = FindNamedWall(segment)) return mWallIds->First(section->Id());
    return mGraphs[10]->FindWall(Points(segment)) ? kFenceId : 0; // a fence: the fence id
}

WorldName cPartitionManager::WallName(const uint16_t *record) { return {mWallPatterns->NameOf(record)}; }

WorldName cPartitionManager::GetWallRecord(const WallSegment *segment)
{
    const WallSegment canonical = WallSegmentOf(segment);
    uint16_t record = 0; // no wall: record 0
    if (cIWallSection *const section = FindNamedWall(segment))
        record = mWallIds->Half(section->Id(), SameWay(*segment, canonical) ? 0 : 1);
    return WallName(&record);
}

void cPartitionManager::WallPatternNames(PatternNameSet *out)
{
    if (!out) return;
    for (const auto &use : mWallPatterns->mUses) out->insert(use.first);
}

bool cPartitionManager::UsesWallPattern(const WorldName *name)
{
    return mWallPatterns->mUses.find(name->text) != mWallPatterns->mUses.end();
}

uint32_t cPartitionManager::SegmentCount()
{
    uint32_t count = mGraphs[7] ? mGraphs[7]->SectionCount() : 0;
    if (mGraphs[10]) count += mGraphs[10]->SectionCount();
    return count;
}

WallSegment cPartitionManager::GetSegment(uint32_t index)
{
    // The named walls, then the fences.
    const uint32_t walls = mGraphs[7]->SectionCount();
    if (index < walls) return SectionSegment(mGraphs[7]->SectionAt(index));
    return GetFence(index - walls);
}

uint32_t cPartitionManager::WallEdgeCount(const LayerVertex *vertex)
{
    if (!mGraphs[7]) return 0;
    cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex));
    return found ? uint32_t(found->EdgeCount()) : 0;
}

WallSegment cPartitionManager::WallEdgeAt(const LayerVertex *vertex, uint32_t index)
{
    if (!mGraphs[7] || index >= WallEdgeCount(vertex)) return kNoSegment;
    cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex));
    if (!found) return kNoSegment;
    cIWallEdge *edge = found->FirstEdge();
    for (uint32_t i = 0; i < index; ++i) edge = edge->OnextC();
    return {*vertex, VertexAt(edge->DestVertex())};
}

void cPartitionManager::SwapWallPattern(const WorldName *oldName, const WorldName *newName)
{
    mWallPatterns->AddUse(newName->text);
    mWallPatterns->RemoveUse(oldName->text);
}

bool cPartitionManager::SetWallPattern(const WorldName *name, const WallSegment *segment)
{
    const WallSegment canonical = WallSegmentOf(segment);
    cIWallSection *const section = FindNamedWall(segment);
    if (!section) return false;
    const WorldName old = GetWallRecord(segment);
    SwapWallPattern(&old, name);
    const uint16_t id = mWallPatterns->IdOf(name->text);
    mWallIds->SetHalf(section->Id(), SameWay(*segment, canonical) ? 0 : 1, &id);
    if (PostsMessages()) Post<cWallPatternSpec>(kMsgPatternChanged, name->text, *segment, false);
    return true;
}

void cPartitionManager::RepostWalls(int32_t kind)
{
    cIWallGraph *const graph = GraphForKind(kind);
    if (graph) {
        const uint32_t count = graph->SectionCount();
        for (uint32_t i = 0; i < count; ++i) {
            const WallSegment drawn = SectionSegment(graph->SectionAt(i));
            const WallSegment canonical = WallSegmentOf(&drawn);
            const WallSegment reversed = Reversed(canonical);
            const WorldName nameA = GetWallRecord(&canonical);
            const WorldName nameB = GetWallRecord(&reversed);
            const uint32_t id = GetWallId(&canonical);
            Message message;
            Attach<cWallRemoveSpec>(message, id, canonical);
            message.Send(kMsgWallRemoving);
            Attach<cWallAddSpec>(message, id, nameA.text, nameB.text, canonical);
            message.Send(kMsgWallAdded);
        }
    }
    Message done;
    if (done.Get()) done.Get()->SetData1(1);
    done.Send(kMsgWallsReposted);
}

void cPartitionManager::RemoveRaisedWalls()
{
    std::set<WallSegment, WallSegmentLess> raised;
    cIWallGraph *const graph = mGraphs[8].Get();
    const uint32_t count = graph->SectionCount();
    for (uint32_t i = 0; i < count; ++i) {
        cIWallSection *const section = graph->SectionAt(i);
        if (!section) continue;
        const WallSegment segment = SectionSegment(section);
        if (WallIsRaised(&segment)) raised.insert(WallSegmentOf(&segment));
    }
    for (const WallSegment &segment : raised) {
        cIWallSection *const section = FindNamedWall(&segment);
        if (!section) continue;
        const uint32_t id = GetWallId(&segment);
        const WallSegment canonical = WallSegmentOf(&segment);
        const WallSegment reversed = Reversed(canonical);
        const WorldName nameA = GetWallRecord(&canonical);
        const WorldName nameB = GetWallRecord(&reversed);
        mWallPatterns->RemoveUse(nameA.text);
        mWallPatterns->RemoveUse(nameB.text);
        mWallIds->Erase(section->Id());
        RemoveFromPartitions(&canonical, id);
    }
}

// ---- unnamed walls (graph 3) and bare segments (graph 9) ----

bool cPartitionManager::AddUnnamedWall(uint32_t id, const WallSegment *segment)
{
    if (!SegmentInWorld(segment, true)) return false;
    AddToPartitions(segment, id);
    if (cIWallSection *const section = mGraphs[3]->FindWall(Points(segment))) mUnnamedIds->Set(section->Id(), &id);
    mAdjacencyDirty = true;
    if (PostsMessages()) Post<cWallAddSpec>(kMsgWallAdded, id, nullptr, nullptr, *segment);
    return true;
}

bool cPartitionManager::RemoveUnnamedWall(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[3]->FindWall(Points(segment));
    if (!section) return false;
    const uint32_t id = mUnnamedIds->First(section->Id());
    const bool posts = PostsMessages();
    Message message;
    if (posts) {
        Attach<cWallRemoveSpec>(message, id, *segment);
        message.Send(kMsgWallRemoving);
    }
    mUnnamedIds->Erase(section->Id());
    RemoveFromPartitions(segment, id);
    if (posts) message.Send(kMsgWallRemoved);
    return true;
}

bool cPartitionManager::AddBareSegment(uint32_t id, const WallSegment *segment)
{
    if (!SegmentInWorld(segment, true)) return false;
    AddToPartitions(segment, id);
    return true;
}

bool cPartitionManager::RemoveBareSegment(const WallSegment *segment)
{
    if (mGraphs[9]->FindWall(Points(segment))) RemoveFromPartitions(segment, kBareSegmentId);
    return true; // also for a segment that has none
}

bool cPartitionManager::HasBareSegment(const WallSegment *segment)
{
    return mGraphs[9]->FindWall(Points(segment)) != nullptr;
}

WallSegment cPartitionManager::BareSegment(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[9]->FindWall(Points(segment));
    return section ? SectionSegment(section) : kNoSegment;
}

uint32_t cPartitionManager::UnnamedWallCount() { return mGraphs[3] ? mGraphs[3]->SectionCount() : 0; }

WallSegment cPartitionManager::GetUnnamedWall(uint32_t index)
{
    if (!mGraphs[3] || index >= UnnamedWallCount()) return kNoSegment;
    return SectionSegment(mGraphs[3]->SectionAt(index));
}

uint32_t cPartitionManager::UnnamedEdgeCount(const LayerVertex *vertex)
{
    if (!mGraphs[3]) return 0;
    cIWallVertex *const found = mGraphs[3]->FindVertex(Point(vertex));
    return found ? uint32_t(found->EdgeCount()) : 0;
}

bool cPartitionManager::HasUnnamedVertex(const LayerVertex *vertex)
{
    return mGraphs[3] && mGraphs[3]->FindVertex(Point(vertex)) != nullptr;
}

bool cPartitionManager::UnnamedInCell(const worlditer::TileCoord *cell)
{
    worlditer::TileBoxIterator it;
    it.ConstructBits(cell, cell);
    for (; !it.Done(); it.NextBit()) {
        worlditer::TileCoordBit edge{};
        it.GetBit(&edge);
        if (edge.bit == 8 || edge.bit == 4) continue; // the far edges belong to the neighbours
        if (UnnamedOnCellEdge(&edge)) return true;
    }
    return false;
}

bool cPartitionManager::UnnamedOnCellEdge(const worlditer::TileCoordBit *edge)
{
    const WallSegment segment = CellEdgeSegment(edge);
    return HasUnnamedSegment(&segment);
}

bool cPartitionManager::HasUnnamedSegment(const WallSegment *segment)
{
    return mGraphs[3] && mGraphs[3]->FindWall(Points(segment)) != nullptr;
}

WallSegment cPartitionManager::UnnamedSegment(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[3]->FindWall(Points(segment));
    return section ? SectionSegment(section) : kNoSegment;
}

uint32_t cPartitionManager::UnnamedWallId(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[3]->FindWall(Points(segment));
    return section ? mUnnamedIds->First(section->Id()) : 0;
}

uint32_t cPartitionManager::Kind2IdAt(const LayerVertex *vertex)
{
    if (!mGraphs[3]) return 0;
    cIWallVertex *const found = mGraphs[3]->FindVertex(Point(vertex));
    if (!found) return 0;
    cIWallEdge *const first = found->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const WallSegment segment{*vertex, VertexAt(edge->DestVertex())};
        const uint32_t id = UnnamedWallId(&segment);
        if (worldcatalog::IsKind2(&id)) return id;
        edge = edge->OnextC();
    } while (edge != first);
    return 0;
}

// ---- fences (graph 10) ----

bool cPartitionManager::AddFence(uint32_t id, const WorldName *nameA, const WorldName *nameB,
                                 const WallSegment *segment)
{
    if (!SegmentInWorld(segment, true)) return false;
    if (mGraphs[10]->FindWall(Points(segment))) return false;
    AddToPartitions(segment, id);
    // The id must file the fence in graph 10 (IsFenceId): the original reads it unchecked.
    cIWallSection *const section = mGraphs[10]->FindWall(Points(segment));
    const int32_t key = section->Id();
    mFencePatterns->AddUse(nameA->text);
    mFencePatterns->AddUse(nameB->text);
    const uint16_t a = mFencePatterns->IdOf(nameA->text);
    const uint16_t b = mFencePatterns->IdOf(nameB->text);
    mFenceIds->Set(key, &id);
    mFenceIds->SetHalf(key, 0, &a);
    mFenceIds->SetHalf(key, 1, &b);
    if (PostsMessages()) Post<cWallAddSpec>(kMsgWallAdded, id, nameA->text, nameB->text, *segment);
    return true;
}

bool cPartitionManager::RemoveFence(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[10]->FindWall(Points(segment));
    if (!section) return true;
    const bool posts = PostsMessages();
    Message message;
    if (posts) {
        Attach<cWallRemoveSpec>(message, kFenceId, *segment);
        message.Send(kMsgWallRemoving);
    }
    const WallSegment canonical = FenceSegment(segment);
    const WallSegment reversed = Reversed(canonical);
    const WorldName nameA = GetFenceRecord(&canonical);
    const WorldName nameB = GetFenceRecord(&reversed);
    mFencePatterns->RemoveUse(nameA.text);
    mFencePatterns->RemoveUse(nameB.text);
    mFenceIds->Erase(section->Id());
    RemoveFromPartitions(segment, kFenceId);
    if (posts) message.Send(kMsgWallRemoved);
    return true;
}

uint32_t cPartitionManager::FenceCount() { return mGraphs[10] ? mGraphs[10]->SectionCount() : 0; }

WallSegment cPartitionManager::GetFence(uint32_t index)
{
    if (!mGraphs[10] || index >= FenceCount()) return kNoSegment;
    return SectionSegment(mGraphs[10]->SectionAt(index));
}

uint32_t cPartitionManager::FenceEdgeCount(const LayerVertex *vertex)
{
    if (!mGraphs[10]) return 0;
    cIWallVertex *const found = mGraphs[10]->FindVertex(Point(vertex));
    return found ? uint32_t(found->EdgeCount()) : 0;
}

bool cPartitionManager::HasFenceVertex(const LayerVertex *vertex)
{
    return mGraphs[10] && mGraphs[10]->FindVertex(Point(vertex)) != nullptr;
}

bool cPartitionManager::FenceInCell(const worlditer::TileCoord *cell)
{
    worlditer::TileBoxIterator it;
    it.ConstructBits(cell, cell);
    for (; !it.Done(); it.NextBit()) {
        worlditer::TileCoordBit edge{};
        it.GetBit(&edge);
        if (edge.bit == 8 || edge.bit == 4) continue;
        if (FenceOnCellEdge(&edge)) return true;
    }
    return false;
}

bool cPartitionManager::FenceOnCellEdge(const worlditer::TileCoordBit *edge)
{
    const WallSegment segment = CellEdgeSegment(edge);
    return HasFenceSegment(&segment);
}

bool cPartitionManager::HasFenceSegment(const WallSegment *segment)
{
    return mGraphs[10] && mGraphs[10]->FindWall(Points(segment)) != nullptr;
}

WallSegment cPartitionManager::FenceSegment(const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[10]->FindWall(Points(segment));
    return section ? SectionSegment(section) : kNoSegment;
}

bool cPartitionManager::FenceOnDiagonal(const worlditer::TileCoord *cell)
{
    const worlditer::TileCoordBit rising{cell->x, cell->y, cell->level, 0x20};
    const worlditer::TileCoordBit falling{cell->x, cell->y, cell->level, 0x10};
    return FenceOnCellEdge(&rising) || FenceOnCellEdge(&falling);
}

bool cPartitionManager::IsSolid(const WallSegment *segment)
{
    const uint32_t id = GetWallId(segment);
    return worldcatalog::IsSolidWall(&id) || HasFenceSegment(segment);
}

WorldName cPartitionManager::FenceName(const uint16_t *record) { return {mFencePatterns->NameOf(record)}; }

WorldName cPartitionManager::GetFenceRecord(const WallSegment *segment)
{
    uint16_t record = 0; // no fence: record 0
    if (cIWallSection *const section = mGraphs[10]->FindWall(Points(segment))) {
        const WallSegment canonical = FenceSegment(segment);
        record = mFenceIds->Half(section->Id(), SameWay(*segment, canonical) ? 0 : 1);
    }
    return FenceName(&record);
}

void cPartitionManager::SwapFencePattern(const WorldName *oldName, const WorldName *newName)
{
    mFencePatterns->AddUse(newName->text);
    mFencePatterns->RemoveUse(oldName->text);
}

bool cPartitionManager::SetFencePattern(const WorldName *name, const WallSegment *segment)
{
    cIWallSection *const section = mGraphs[10]->FindWall(Points(segment));
    if (!section) return false;
    const WallSegment canonical = FenceSegment(segment);
    const WorldName old = GetFenceRecord(segment);
    SwapFencePattern(&old, name);
    const uint16_t id = mFencePatterns->IdOf(name->text);
    mFenceIds->SetHalf(section->Id(), SameWay(*segment, canonical) ? 0 : 1, &id);
    if (PostsMessages()) Post<cWallPatternSpec>(kMsgPatternChanged, name->text, *segment, true);
    return true;
}

// ---- fence posts ----

bool cPartitionManager::HasPost(const LayerVertex *vertex) { return mPosts->Contains(*vertex); }

uint32_t cPartitionManager::PostCount() { return uint32_t(mPosts->mMap.size()); }

uint32_t cPartitionManager::GetPostId(const LayerVertex *vertex) { return mPosts->ValueOf(*vertex); }

uint32_t cPartitionManager::CountWallsWithId(const LayerVertex *vertex, const uint32_t *id)
{
    if (!mGraphs[7]) return 0;
    cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex));
    if (!found) return 0;
    uint32_t count = 0;
    cIWallEdge *const first = found->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const WallSegment segment{*vertex, VertexAt(edge->DestVertex())};
        const uint32_t wall = GetWallId(&segment);
        if (worldcatalog::IsKind1Or3(&wall) && wall == *id) ++count;
        edge = edge->OnextC();
    } while (edge != first);
    return count;
}

uint32_t cPartitionManager::WallsAtVertex(const LayerVertex *vertex, uint32_t *distinctProducts)
{
    if (!mGraphs[7]) return 0;
    std::set<uint32_t> products;
    uint32_t count = 0;
    if (cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex))) {
        cIWallEdge *const first = found->FirstEdge();
        cIWallEdge *edge = first;
        do {
            const WallSegment segment{*vertex, VertexAt(edge->DestVertex())};
            const uint32_t id = GetWallId(&segment);
            if (worldcatalog::IsKind1Or3(&id)) {
                ++count;
                if (worldcatalog::FenceResource(&id) != 0) products.insert(id);
            }
            edge = edge->OnextC();
        } while (edge != first);
    }
    if (distinctProducts) *distinctProducts = uint32_t(products.size());
    return count;
}

bool cPartitionManager::SetPost(const LayerVertex *vertex, uint32_t value)
{
    if (mPosts->Contains(*vertex)) {
        const uint32_t current = mPosts->ValueOf(*vertex);
        if (worldcatalog::IsKind1Or3(&current) && CountWallsWithId(vertex, &value) != 0 &&
            worldcatalog::FenceRegionHeight(&current) < worldcatalog::FenceRegionHeight(&value)) {
            RemovePost(vertex);
            worldheights::ObjectQueryAt(vertex, worldcatalog::FenceRegionHeight(&value));
        }
    }
    const bool added = mPosts->Set(*vertex, value);
    if (added && PostsMessages()) Post<cFencePostSpec>(kMsgPostAdded, value, *vertex);
    return added;
}

bool cPartitionManager::RemovePost(const LayerVertex *vertex)
{
    const uint32_t old = mPosts->ValueOf(*vertex);
    const bool removed = mPosts->Remove(*vertex);
    if (removed && PostsMessages()) Post<cFencePostSpec>(kMsgPostRemoved, old, *vertex);
    return removed;
}

bool cPartitionManager::RemovePostAs(const LayerVertex *vertex, uint32_t id)
{
    // The original asks the catalog whether the id is a wall kind's and drops the answer (a catalog read only).
    static_cast<void>(worldcatalog::IsKind1Or3(&id));
    const bool removed = mPosts->Remove(*vertex);
    if (removed && PostsMessages()) Post<cFencePostSpec>(kMsgPostRemoved, id, *vertex);
    return removed;
}

bool cPartitionManager::PlacePost(const LayerVertex *vertex, uint32_t value)
{
    // A new post, then the best post for its walls (UpdatePost through the vtable, as the original).
    const bool added = mPosts->Set(*vertex, value);
    if (added) UpdatePost(vertex);
    return added;
}

uint32_t cPartitionManager::BestPostFor(const LayerVertex *vertex)
{
    if (UnnamedEdgeCount(vertex) != 0) return Kind2IdAt(vertex);
    // ORIGINAL-BUG: the original starts the best value at the vertex pointer's bits read as a float. Heap addresses
    // read that way are tiny normal numbers (around 1e-23), and no partition value lies between zero and them, so
    // ours starts at zero.
    uint32_t best = 0;
    float bestValue = 0.0f;
    if (!mGraphs[7]) return best;
    cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex));
    if (!found) return best;
    cIWallEdge *const first = found->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const WallSegment segment{*vertex, VertexAt(edge->DestVertex())};
        const uint32_t id = GetWallId(&segment);
        if (worldcatalog::IsKind1Or3(&id)) {
            const float value = worldcatalog::FenceRegionHeight(&id);
            if (value > bestValue) {
                bestValue = value;
                best = id;
            }
        }
        edge = edge->OnextC();
    } while (edge != first);
    return best;
}

void cPartitionManager::UpdatePost(const LayerVertex *vertex)
{
    if (!HasPost(vertex) || !PostsMessages()) return;
    const uint32_t old = GetPostId(vertex);
    const bool wallPost = worldcatalog::IsKind1Or3(&old);
    const uint32_t unnamed = UnnamedEdgeCount(vertex);
    if (wallPost || unnamed == 0) {
        const uint32_t best = BestPostFor(vertex);
        if (best == old) {
            if (unnamed != 0) {
                const uint32_t value = Kind2IdAt(vertex);
                mPosts->Remove(*vertex);
                mPosts->Set(*vertex, value);
            }
        } else {
            mPosts->Remove(*vertex);
            mPosts->Set(*vertex, best);
            worldheights::ObjectQueryAt(vertex, worldcatalog::FenceRegionHeight(&best));
        }
    }
    Post<cFencePostSpec>(kMsgPostUpdated, old, *vertex);
}

bool cPartitionManager::IsStraightPost(const LayerVertex *vertex)
{
    if (!mGraphs[7]) return false;
    cIWallVertex *const found = mGraphs[7]->FindVertex(Point(vertex));
    if (!found) return false;
    std::vector<LayerVertex> ends;
    uint32_t walls = 0;
    cIWallEdge *const first = found->FirstEdge();
    cIWallEdge *edge = first;
    do {
        const LayerVertex end = VertexAt(edge->DestVertex());
        const WallSegment segment{*vertex, end};
        const uint32_t id = GetWallId(&segment);
        if (worldcatalog::IsKind1Or3(&id)) {
            ends.push_back(end);
            ++walls;
        }
        edge = edge->OnextC();
    } while (edge != first);
    if (walls != 2 || ends.size() != 2) return false;
    // Straight when the two walls' directions have no cross product (to 32 ulps of zero).
    const float dx0 = ends[0].x - vertex->x, dy0 = ends[0].y - vertex->y;
    const float dx1 = ends[1].x - vertex->x, dy1 = ends[1].y - vertex->y;
    const float cross = dx0 * dy1 - dy0 * dx1;
    // The original takes the length of the full 3-D cross product (its other two terms are zero for walls on one
    // level) in double, after squaring in float: kept, since a tiny cross squares to zero (|cross| would not). Its
    // fabs of the root changes nothing and is left out.
    const float length = float(std::sqrt(double(cross * cross)));
    uint32_t bits;
    std::memcpy(&bits, &length, sizeof bits);
    return (bits & ~0x1fu) == 0;
}

bool cPartitionManager::PrunePosts(LayerVertexList *out)
{
    LayerVertexList posts;
    mPosts->Vertices(posts);
    for (const LayerVertex &post : posts)
        if (WallsAtVertex(&post, nullptr) == 0 && UnnamedEdgeCount(&post) == 0) mPosts->Remove(post);
    return mPosts->Vertices(*out);
}

// ---- rooms ----

cIWallGraph *cPartitionManager::GraphForKind(int32_t kind)
{
    // The callers' kinds: the role graphs, then the three room graphs, the unnamed walls and the rest in order.
    static constexpr int8_t kGraphOfKind[kGraphCount] = {0, 1, 2, 4, 5, 6, 3, 7, 8, 9, 10, 11};
    return kind >= 0 && kind < kGraphCount ? mGraphs[kGraphOfKind[kind]].Get() : nullptr;
}

void cPartitionManager::BroadcastRoomChanges()
{
    for (auto &rooms : mRooms) rooms->BroadcastDirty();
}

void cPartitionManager::SetRegion(uint32_t key, const PartitionRegion *region, bool enabled)
{
    mRegions[key] = {*region, enabled};
}

bool cPartitionManager::RegionCorners(uint32_t key, const float *offset, float *out)
{
    const auto it = mRegions.find(key);
    if (it == mRegions.end() || !it->second.enabled) return false;
    const PartitionRegion &rect = it->second.rect;
    out[0] = rect.minX + offset[0];
    out[1] = rect.minY + offset[1];
    out[2] = rect.maxX + offset[0];
    out[3] = rect.maxY + offset[1];
    return true;
}

float cPartitionManager::RegionHeight(uint32_t key)
{
    const auto it = mRegions.find(key);
    return it == mRegions.end() ? -1.0f : it->second.rect.height;
}

// ORIGINAL-BUG: the room slots index the room managers with RoomKindIndex unchecked (a kind past 2 reads before the
// array); ours answers as for a missing manager.
void cPartitionManager::GetTiles(int16_t room, QuadrantList *out, int32_t kind)
{
    const int32_t index = RoomKindIndex(kind);
    if (index >= 0 && mRooms[index]) mRooms[index]->QuadrantsOf(room, out);
}

TileQuadrant cPartitionManager::FirstTile(int16_t room, int32_t kind)
{
    const int32_t index = RoomKindIndex(kind);
    return index >= 0 && mRooms[index] ? mRooms[index]->FirstQuadrant(room) : kNoQuadrant;
}

TileQuadrant cPartitionManager::RandomTile(int16_t room, int32_t kind)
{
    const int32_t index = RoomKindIndex(kind);
    return index >= 0 && mRooms[index] ? mRooms[index]->RandomQuadrant(room) : kNoQuadrant;
}

int16_t cPartitionManager::GetRoomAtTile(const TileQuadrant *tile, int32_t kind, bool exact)
{
    const int32_t index = RoomKindIndex(kind);
    return index >= 0 && mRooms[index] ? mRooms[index]->RoomAt(tile, exact) : int16_t(-1);
}

int16_t cPartitionManager::GetRoomAtPosition(const float *position, int32_t kind, bool exact)
{
    TileQuadrant tile{};
    worldmath::PositionToTileQuadrant(&tile, position);
    return GetRoomAtTile(&tile, kind, exact);
}

void cPartitionManager::GetRooms(int32_t kind, RoomIdSet *out)
{
    const int32_t index = RoomKindIndex(kind);
    if (index >= 0 && mRooms[index]) mRooms[index]->RoomIds(out);
}

void cPartitionManager::GetRoomsOnLevel(int32_t level, int32_t kind, RoomIdSet *out)
{
    const int32_t index = RoomKindIndex(kind);
    if (index >= 0 && mRooms[index]) mRooms[index]->RoomIdsOnLevel(level, out);
}

void cPartitionManager::RebuildAdjacency()
{
    // Rooms (of kind 2) are next to each other across every room wall that is not solid.
    mAdjacency.clear();
    cIWallGraph *const graph = mGraphs[6].Get();
    if (!graph) return; // no graphs before the first Rebuild
    const uint32_t count = graph->SectionCount();
    for (uint32_t i = 0; i < count; ++i) {
        const WallSegment segment = SectionSegment(graph->SectionAt(i));
        if (IsSolid(&segment)) continue;
        TileQuadrant front{}, back{};
        worldrect::SegmentToQuadrants(&front, Points(&segment));
        worldrect::ReversedSegmentToQuadrants(&back, Points(&segment));
        const int16_t a = mRooms[2]->RoomAt(&front, false);
        const int16_t b = mRooms[2]->RoomAt(&back, false);
        mAdjacency[a].insert(b);
        mAdjacency[b].insert(a);
    }
}

const RoomIdSet *cPartitionManager::AdjacentRooms(int16_t room)
{
    if (mAdjacencyDirty) {
        mAdjacencyDirty = false;
        RebuildAdjacency();
    }
    return &mAdjacency[room];
}

} // namespace nTSWorld
