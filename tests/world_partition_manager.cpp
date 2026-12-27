// nTSWorld::cPartitionManager (lane 261207j, WL-2b) against the original, through the lotfx fixture (tests/lotfx.h). The
// manager's sub-objects are real on each side: the original manager runs the original wall graphs, room managers,
// layers and string maps, ours runs ours.
//
// World_PartitionManager: per seed, a planted world (our cWorldDB over a random lot), a catalog of a dozen wall ids (the
// kinds, flags and products the manager sorts walls by; some flags random per seed), and a manager from the original
// factory 0x815910 or ours (a quarter of the seeds: the hooked constructor 0x813be0 on memory of our own). Init, the bounds
// (the lot with a border of one), the levels, Rebuild; then random operations through the vtable: adding and removing
// named walls, unnamed walls, bare segments and fences (unit walls along the axes between the lot's inner corners), every
// query slot, posts, patterns, rooms, regions, GraphForKind, RepostWalls, RemoveRaisedWalls, Write, Read, Restart, Reset,
// ShiftLevels, SetLevelCount, QueryInterface and AddRef / Release. After each: the answer and outputs, the manager's
// scalar words, which sub-objects it has, its walls (every segment and id), the posts, the graphs' counts, and the call
// log (the catalog, the persist system, the messages with their data by content). The final Release's freed sizes too.
//
// Stand-ins (both sides call the same): 0x7e2050 (WallIsRaised; ours is worldheights::SegmentOnDeckFoundation, tested
// in its own file: a hash of the segment, logged),
// 0x7f2340 and 0x7e2db0 (as tests/world_wall_graph.cpp: the room behind a wall through the side's room manager of the
// kind, the wall at a point), and the CRT's rand (0x83c90a, library code).
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The wall graph's and room manager's own narrowings (tests/world_wall_graph.cpp, tests/world_room_manager.cpp):
//    walls end on the lot's inner corners, on lot levels; no wall twice (any kind: they share graphs) and none across
//    another (axis walls only, so no crossing and no closed triangle); ShiftLevels and SetLevelCount run without walls,
//    by fewer levels than the grid has.
//  - Restart and Reset are followed by Rebuild, as the game's lot load does (Restart leaves no graphs).
//  - The room slots take kinds 0..2 (the game's three room kinds; ORIGINAL-BUG past them).
//  - The segment getters 29 / 46 / 73 (BareSegment, UnnamedSegment, FenceSegment) and GetPostId run only after their
//    Has slot says the wall or post exists: on a missing one the original reads through a null section or the map's
//    head node.
//  - DumpManager queries the slots only once graph 7 exists (0x3c + 4*7, null until the first Rebuild: Init leaves the
//    graphs null); the member words are dumped either way, and the pre-Rebuild block calls the null-graph slots.
//
// Covered (db/status/cPartitionManager.jsonl), by RVA:
// 0x813be0 cPartitionManager, 0x813e40 ~cPartitionManager, 0x814230 DeletingDestructor, 0x814260 PlacePost
//   0x8142a0 AddUnnamedWall, 0x8144f0 AddBareSegment, 0x8145e0 ShiftLevels, 0x814650 SetLevelCount, 0x814680 SetPost
//   0x8148b0 AddFence, 0x814be0 AddWall, 0x814d60 AddNamedWall, 0x814f00 AddToPartitions, 0x8150c0 IsStraightPost
//   0x815350 HasUnnamedVertex, 0x815370 Kind2IdAt, 0x815440 UnnamedOnCellEdge, 0x815620 UnnamedInCell
//   0x8156e0 HasUnnamedSegment, 0x815700 GetUnnamedWall, 0x8157c0 UnnamedSegment, 0x815830 UnnamedWallId
//   0x815860 FirstTile, 0x8158b0 GetTiles, 0x8158e0 BroadcastRoomChanges, 0x815910 Create, 0x815970 ClassId
//   0x815990 PrunePosts, 0x815ae0 Init, 0x815d90 Reset, 0x815e50 CreateGraphs, 0x815f10 GetRooms
//   0x815f30 GetRoomsOnLevel, 0x815f60 HasBareSegment, 0x815f80 BareSegment, 0x815ff0 UsesWallPattern
//   0x8160a0 RemovePost, 0x816230 Read, 0x816460 ReadLegacyGraph, 0x816650 AdjacentRooms, 0x8166c0 UnnamedWallCount
//   0x8166d0 UnnamedEdgeCount, 0x816700 WallsAtVertex, 0x8168e0 CountWallsWithId, 0x8169c0 PostCount
//   0x8169d0 FenceCount, 0x8169e0 FenceEdgeCount, 0x816a10 SegmentCount, 0x816a40 WallEdgeCount, 0x816a70 IsSolid
//   0x816ac0 HasPost, 0x816ad0 RegionCorners, 0x816b90 RegionHeight, 0x816bf0 GetPostId, 0x816c40 QueryInterface
//   0x816d40 RandomTile, 0x817080 RepostWalls, 0x817410 Rebuild, 0x817490 RemoveUnnamedWall
//   0x817790 RemoveRaisedWalls, 0x817c70 RemoveBareSegment, 0x817cd0 RemovePostAs, 0x817e60 RemoveFence
//   0x818120 RemoveWall, 0x8183d0 RemoveFromPartitions, 0x818610 GetRoomAtTile, 0x818640 GetRoomAtPosition
//   0x818680 RoomKindIndex, 0x8186b0 RoomResourceType, 0x8186f0 Write, 0x8188e0 SetLevels, 0x818900 SetBounds
//   0x818920 SetRegion, 0x818a10 SetFencePattern, 0x818d20 SetWallPattern, 0x819030 Shutdown, 0x819110 HasFenceVertex
//   0x819130 FenceOnCellEdge, 0x819310 FenceInCell, 0x8193d0 HasFenceSegment, 0x8193f0 FenceOnDiagonal
//   0x819470 GetFence, 0x819520 GetFenceRecord, 0x819700 FenceName, 0x819720 FenceSegment, 0x819790 BestPostFor
//   0x8198b0 Restart, 0x8198d0 RebuildAdjacency, 0x819a90 UpdatePost, 0x819cc0 SwapFencePattern
//   0x819cf0 SwapWallPattern, 0x819d90 HasWallVertex, 0x819db0 WallSectionOnCellEdge, 0x819f90 WallOnCellEdge
//   0x819fb0 HasWallSegment, 0x819fd0 GraphResourceType, 0x81a080 WallOnDiagonal, 0x81a100 WallHasRecord
//   0x81a130 GetSegment, 0x81a1d0 WallEdgeAt, 0x81a2a0 GetWallRecord, 0x81a480 WallName, 0x81a4a0 WallPatternNames
//   0x81a5d0 WallSegmentOf, 0x81a670 GetWallId, 0x81a6b0 GraphForKind
//   Thunks and the trapped helper: 0x816c75 QueryInterface (+4 face), 0x8141dc DeletingDestructor (+4 face, the final
//   Release), 0x815340 FindNamedWall (8 bytes, reached through the wall queries)
#include "world/WorldHeights.h"
#include "lotfx.h"

#include "code_patch.h"
#include "free_recorder.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallSnap.h"
#include "world/cPartitionManager.h"
#include "world/cRoomManager.h"
#include "world/WorldStructureQueries.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <set>
#include <vector>

namespace {

using nTSWorld::cPartitionManager;
using nTSWorld::cRoomManager;
using nTSWorld::LayerVertex;
using nTSWorld::PartitionRegion;
using nTSWorld::TileQuadrant;
using nTSWorld::WallSegment;
using nTSWorld::WorldName;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Manager = cPartitionManager;

enum : unsigned { kPersist = lotfx::kFirstFree, kEntry, kProduct };
static_assert(uint32_t(kProduct) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kPersistCell = 0x10faf6c;
constexpr uint32_t evStep = 0x91, evRoomBehind = 0x92, evWallAt = 0x93, evWrite = 0x94, evRead = 0x95, evRaised = 0x96,
                   evData = 0x97, evValue = 0x98;

difftest::Context *gCtx = nullptr;
bool gOriginal = false;
void *gManager = nullptr; // the side's partition manager, for the stand-ins
int32_t gStandLevel = 0;
std::mt19937 gRng;

template <class T> uint32_t Bits(T v)
{
    static_assert(sizeof(T) == 4);
    uint32_t u;
    std::memcpy(&u, &v, 4);
    return u;
}
uint32_t Word(const void *base, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const char *>(base) + offset, 4);
    return w;
}
void *WordPtr(const void *base, uint32_t offset) { return reinterpret_cast<void *>(uintptr_t(Word(base, offset))); }

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}
// A slot returning a class by value: MSVC passes the hidden pointer first and returns it in eax (`ret 4 + 4*args`);
// the returned pointer is logged so a body that returned anything else would differ.
template <class T, class... A> T SlotOut(void *face, unsigned slot, A... a)
{
    T out{};
    auto fn = reinterpret_cast<T *(__thiscall *)(void *, T *, A...)>((*static_cast<void ***>(face))[slot]);
    Ev(fn(face, &out, a...) == &out);
    return out;
}

void LogString(const char *s)
{
    if (!s) return Ev(0xffffffffu);
    const size_t n = std::strlen(s);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s + i, (std::min)(size_t(4), n - i));
        Ev(w);
    }
}
void LogWords(const void *p, uint32_t offset, int n)
{
    for (int i = 0; i < n; ++i) Ev(Word(p, offset + 4 * i));
}

int __cdecl StandRand() { return std::rand(); }

// 0x7e2050 (__cdecl): whether a wall stands raised; a hash of its points. RemoveRaisedWalls runs with a fresh salt (the
// terrain moved since the walls were filed), so some of graph 8's walls now stand raised.
uint32_t gRaisedSalt = 0;
bool __cdecl StandWallIsRaised(const float *segment)
{
    Ev(evRaised);
    uint32_t h = 0x811c9dc5u ^ gRaisedSalt;
    for (int i = 0; i < 6; ++i) {
        Ev(Bits(segment[i]));
        h = (h ^ Bits(segment[i])) * 16777619u;
    }
    return h % 3 == 0;
}

// 0x7f2340 (__cdecl): the room on the left of the segment: the room manager of the kind's room at the segment's quarter.
uint32_t __cdecl StandRoomBehindWall(const float *segment, int32_t kind)
{
    Ev(evRoomBehind);
    for (int i = 0; i < 6; ++i) Ev(Bits(segment[i]));
    Ev(uint32_t(kind));
    if (!gManager || kind < 0 || kind > 2) return 0xffff;
    void *const rooms = WordPtr(gManager, 0x30 + 4 * uint32_t(kind));
    if (!rooms) return 0xffff;
    TileQuadrant q{};
    worldrect::SegmentToQuadrants(&q, segment);
    return uint16_t(Slot<int16_t>(rooms, 14, static_cast<const TileQuadrant *>(&q), false));
}

// 0x7e2db0 (__cdecl): the wall through a point: a unit wall along x at the point's tile (on gStandLevel), or none.
bool __cdecl StandWallAtPoint(const float *point, float *out)
{
    Ev(evWallAt);
    for (int i = 0; i < 3; ++i) Ev(Bits(point[i]));
    const uint32_t h = Bits(point[0]) * 2654435761u ^ Bits(point[1]) * 40503u;
    if (h % 4 == 0) return false;
    const float x = std::floor(point[0]), y = std::floor(point[1]);
    const bool flip = (h >> 8) % 2 != 0;
    out[0] = flip ? x + 1.0f : x;
    out[1] = y;
    std::memcpy(&out[2], &gStandLevel, 4);
    out[3] = flip ? x : x + 1.0f;
    out[4] = y;
    std::memcpy(&out[5], &gStandLevel, 4);
    return true;
}

// ---- the catalog ----

struct EntryRow {
    uint32_t id;
    int32_t kind;
    int32_t slot80;
    uint8_t f8c, f90, f94, f98, fa0;
    const char *product; // null: no product
    uint32_t resource;
    uint8_t p10, p11;
    float value; // the partitions' slot 84
};
constexpr uint32_t kDefaultWallId = 0x2d0ea907, kBareId = 300, kFenceId = 0x12d, kNoEntryId = 0x999;
EntryRow gEntries[] = {
    {0x101, 1, 1, 1, 1, 1, 1, 1, "WallA", 0x51, 1, 1, 1.5f},
    {0x102, 3, 0, 1, 1, 1, 1, 1, "WallB", 0x52, 0, 1, 2.5f},
    {0x103, 1, 2, 0, 1, 0, 1, 1, nullptr, 0, 0, 0, 0.5f},
    {0x104, 1, 4, 1, 0, 1, 0, 1, "", 0x54, 1, 0, 3.0f},
    {0x105, 0, 0, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 0.0f},
    {0x106, 2, 0, 0, 1, 1, 1, 0, nullptr, 0, 0, 0, 0.0f},
    {kBareId, 4, 0, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 0.0f},
    {kFenceId, 1, 0, 1, 0, 0, 0, 1, "Fence", 0x5d, 0, 0, 4.0f},
    {0x107, 3, 0, 1, 1, 0, 1, 1, "WallC", 0x57, 1, 1, 0.25f},
    {kDefaultWallId, 1, 1, 1, 1, 1, 1, 1, "Default", 0x5f, 0, 0, 1.0f},
};
constexpr uint32_t kWallIds[] = {0x101, 0x102, 0x103, 0x104, 0x105, 0x107, kNoEntryId, kDefaultWallId};
uint32_t gEntryId = 0;

const EntryRow *FindEntry(uint32_t id)
{
    for (const EntryRow &e : gEntries)
        if (e.id == id) return &e;
    return nullptr;
}
uint32_t CatalogEntry(Obj *, uint32_t *a)
{
    gEntryId = a[0];
    return FindEntry(a[0]) ? P(&F(kEntry)) : 0;
}
template <unsigned Slot> uint32_t EntrySlot(Obj *, uint32_t *)
{
    const EntryRow *e = FindEntry(gEntryId);
    if (!e) return 0;
    switch (Slot) {
    case 24: return uint32_t(e->kind);
    case 32: return uint32_t(e->slot80);
    case 35: return e->f8c;
    case 36: return e->f90;
    case 37: return e->f94;
    case 38: return e->f98;
    case 40: return e->fa0;
    default: return 0;
    }
}
uint32_t CatalogProduct(Obj *, uint32_t *a)
{
    gEntryId = a[0];
    const EntryRow *e = FindEntry(a[0]);
    return e && e->product ? P(&F(kProduct)) : 0;
}
template <unsigned Slot> uint32_t ProductSlot(Obj *, uint32_t *)
{
    const EntryRow *e = FindEntry(gEntryId);
    if (!e || !e->product) return 0;
    switch (Slot) {
    case 8: return P(e->product);
    case 9: return e->resource;
    case 10: return e->p10;
    case 11: return e->p11;
    default: return 0;
    }
}
// The world database's partitions (the fake kPartitions): slot 84, the value of a wall id (a float in st0).
float __fastcall PartitionRegionHeight(Obj *self, void *, uint32_t key)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(84);
    Ev(key);
    const EntryRow *e = FindEntry(key);
    return e ? e->value : -1.0f;
}

// ---- the persist system ----

// A resource the manager saves: which of its sub-object words (+0x30 on) it is a face of, else 0xffff.
uint32_t Member(uint32_t a)
{
    if (!gManager || !a) return a ? 0xffffu : 0;
    for (uint32_t k = 0; k < 24; ++k) {
        const uint32_t w = Word(gManager, 0x30 + 4 * k);
        if (w && a - w < 0x10) return k;
    }
    return 0xffffu;
}
uint32_t PersistResult() { return gRng() % 4 == 0 ? 1 + gRng() % 3 : 0; }
uint32_t ReadSegment(Obj *, uint32_t *a)
{
    Ev(evRead);
    Ev(Member(a[0]));
    Ev(a[1]);
    Ev(a[2]);
    Ev(a[3] != 0);
    return PersistResult();
}
uint32_t WriteSegment(Obj *, uint32_t *a)
{
    Ev(evWrite);
    Ev(Member(a[0]));
    Ev(a[1]);
    Ev(a[2]);
    return PersistResult();
}

// ---- the framework's class objects: real room managers of the side ----

uint32_t ClassObject(Obj *self, uint32_t *a)
{
    if (a[0] != cRoomManager::kClassId) return lotfx::ClassObject(self, a);
    Ev(svcfx::evCall);
    Ev(cRoomManager::kClassId);
    Ev(a[1]);
    void *const rooms = gOriginal ? gCtx->Original<void *(__cdecl *)()>(0x80b820)()
                                  : static_cast<void *>(static_cast<nTSWorld::cIRoomManager *>(cRoomManager::Create()));
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    return Slot<bool>(rooms, 0, a[1], out) ? 1u : 0u;
}

// ---- the messages, with their data by content ----

constexpr uint32_t kMsgWallAdded = 0x0b4cf313, kMsgWallRemoving = 0xeb4d16d5, kMsgWallRemoved = 0x2b4cf319,
                   kMsgPatternChanged = 0x2b4cf31e, kMsgPostAdded = 0x8b4e14b8, kMsgPostRemoved = 0x8b4e14c0,
                   kMsgPostUpdated = 0x0b537176;

uint32_t __fastcall SendShim(Obj *self, void *, uint32_t message)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(3);
    Ev(1);
    svcfx::LogMessage(message);
    if (message) {
        const void *msg = reinterpret_cast<const void *>(uintptr_t(message));
        const uint32_t type = Word(msg, 0xc);
        const void *data = WordPtr(msg, 0x24);
        Ev(evData);
        if (data) {
            switch (type) {
            case kMsgWallAdded: // id, two names, segment
                Ev(Word(data, 8));
                LogString(static_cast<const char *>(WordPtr(data, 0xc)));
                LogString(static_cast<const char *>(WordPtr(data, 0x10)));
                LogWords(data, 0x14, 6);
                break;
            case kMsgWallRemoving:
            case kMsgWallRemoved: // id, segment
                Ev(Word(data, 8));
                LogWords(data, 0xc, 6);
                break;
            case kMsgPatternChanged: // name, segment, fence
                LogString(static_cast<const char *>(WordPtr(data, 8)));
                LogWords(data, 0xc, 6);
                Ev(Word(data, 0x24) & 0xff);
                break;
            case kMsgPostAdded:
            case kMsgPostRemoved:
            case kMsgPostUpdated: // id, vertex
                Ev(Word(data, 8));
                LogWords(data, 0xc, 3);
                break;
            default: Ev(0xdada); break;
            }
        }
    }
    return self->ret[3];
}

lotfx::Lot BuildSide(uint32_t seed, svcfx::Globals &cells)
{
    std::srand(seed);
    lotfx::Build();
    lotfx::World::Wire();
    F(lotfx::kFramework).Set(3, "ddp", 0, &ClassObject);
    F(lotfx::kServer).table[3] = reinterpret_cast<void *>(&SendShim);
    F(lotfx::kPartitions).Set(84, "d");
    F(lotfx::kPartitions).table[84] = reinterpret_cast<void *>(&PartitionRegionHeight);
    F(kPersist).Set(72, "xxx", 0, &WriteSegment);
    F(kPersist).Set(73, "xxxx", 0, &ReadSegment);
    cells.Set(kPersistCell, &F(kPersist));
    for (uint32_t id : cRoomManager::kRoomMessage) svcfx::DeclareMessage(id, "d---");
    svcfx::DeclareMessage(0, "d---");
    svcfx::DeclareMessage(0xeb425393, "d---"); // walls reposted: data 1
    // The catalog: entries by id, products by key.
    F(lotfx::kCatalog).Set(19, "d", 0, &CatalogEntry);
    F(lotfx::kCatalog).Set(26, "dd", 0, &CatalogProduct);
    F(lotfx::kCatalog).Set(31, "d", 0u);
    F(lotfx::kCatalog).Set(27, 0u, 0u);
    F(kEntry).Set(24, 0u, 0, &EntrySlot<24>);
    F(kEntry).Set(32, 0u, 0, &EntrySlot<32>);
    F(kEntry).Set(35, 0u, 0, &EntrySlot<35>);
    F(kEntry).Set(36, 0u, 0, &EntrySlot<36>);
    F(kEntry).Set(37, 0u, 0, &EntrySlot<37>);
    F(kEntry).Set(38, 0u, 0, &EntrySlot<38>);
    F(kEntry).Set(40, 0u, 0, &EntrySlot<40>);
    F(kProduct).Set(8, 0u, 0, &ProductSlot<8>);
    F(kProduct).Set(9, 0u, 0, &ProductSlot<9>);
    F(kProduct).Set(10, 0u, 0, &ProductSlot<10>);
    F(kProduct).Set(11, 0u, 0, &ProductSlot<11>);
    // The flags that vary per seed (kinds, the 0x80 roles and the a0 flag stay).
    std::mt19937 flags(seed * 31 + 5);
    for (EntryRow &e : gEntries) {
        if (e.id == kBareId || e.id == kFenceId) continue;
        e.f90 = uint8_t(flags() % 2);
        e.f94 = uint8_t(flags() % 2);
        e.f98 = uint8_t(flags() % 2);
        e.p11 = uint8_t(flags() % 2);
    }
    lotfx::Lot lot;
    lot.minX = 1 + int32_t(seed % 2);
    lot.minY = 1 + int32_t(seed / 2 % 2);
    lot.maxX = lot.minX + 2 + int32_t(seed / 4 % 3);
    lot.maxY = lot.minY + 2 + int32_t(seed / 12 % 3);
    lot.minLevel = 0;
    lot.maxLevel = int32_t(seed / 36 % 3);
    return lot;
}

// ---- the walls the test has added ----

struct Edge {
    int32_t x0, y0, x1, y1, level; // canonical: (x0, y0) < (x1, y1)
    bool operator<(const Edge &o) const
    {
        return std::tie(level, x0, y0, x1, y1) < std::tie(o.level, o.x0, o.y0, o.x1, o.y1);
    }
};
WallSegment SegmentOf(const Edge &e, bool reversed)
{
    WallSegment s;
    s.from = {float(reversed ? e.x1 : e.x0), float(reversed ? e.y1 : e.y0), e.level};
    s.to = {float(reversed ? e.x0 : e.x1), float(reversed ? e.y0 : e.y1), e.level};
    return s;
}

void Segment(Blob &b, const WallSegment &s)
{
    b.push_back(Bits(s.from.x));
    b.push_back(Bits(s.from.y));
    b.push_back(uint32_t(s.from.level));
    b.push_back(Bits(s.to.x));
    b.push_back(Bits(s.to.y));
    b.push_back(uint32_t(s.to.level));
}
void Quadrant(Blob &b, const TileQuadrant &q)
{
    b.push_back(uint32_t(q.x));
    b.push_back(uint32_t(q.y));
    b.push_back(uint32_t(q.level));
    b.push_back(q.quadrant);
}
void String(Blob &b, const char *s)
{
    if (!s) return b.push_back(0xffffffffu);
    const size_t n = std::strlen(s);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s + i, (std::min)(size_t(4), n - i));
        b.push_back(w);
    }
}

void DumpManager(Blob &b, void *m)
{
    for (uint32_t off = 8; off < 0x28; off += 4) b.push_back(off == 0xc ? Word(m, off) & 0xffff : Word(m, off));
    for (uint32_t off = 0x30; off < 0x6c; off += 4) b.push_back(Word(m, off) != 0);
    b.push_back(Word(m, 0x74) & 0xff);
    for (uint32_t off = 0x78; off < 0x90; off += 4) b.push_back(Word(m, off) != 0);
    for (uint32_t off : {0x78u, 0x84u, 0x88u}) // the id layers' entry counts (the map's size, +0xc in the layer)
        if (Word(m, off)) b.push_back(Word(WordPtr(m, off), 0xc));
    if (!Word(m, 0x3c + 4 * 7) || !Word(m, 0x80)) return; // graph 7 (null until the first Rebuild), the posts
    const uint32_t segments = Slot<uint32_t>(m, 55);
    b.push_back(segments);
    for (uint32_t i = 0; i < segments; ++i) {
        const WallSegment s = SlotOut<WallSegment>(m, 56, i);
        Segment(b, s);
        b.push_back(Slot<uint32_t>(m, 50, &s));
    }
    if (Word(m, 0x3c + 4 * 10)) b.push_back(Slot<uint32_t>(m, 22));
    if (Word(m, 0x3c + 4 * 3)) b.push_back(Slot<uint32_t>(m, 66));
    b.push_back(Slot<uint32_t>(m, 60));
    for (uint32_t g = 0; g < 12; ++g) {
        void *const graph = WordPtr(m, 0x3c + 4 * g);
        if (!graph) continue;
        b.push_back(Slot<uint32_t>(graph, 15));
        b.push_back(Slot<uint32_t>(graph, 16));
    }
}

struct Counts {
    unsigned added[4] = {}, removed[4] = {}, posts = 0, postsRemoved = 0, patterns = 0, reads = 0, writes = 0,
             reposted = 0, raisedRemoved = 0, rooms = 0, adjacent = 0, regions = 0, shifted = 0, restarts = 0, resets = 0,
             freedAll = 0, records = 0, best = 0;
};

Manager *NewManager(difftest::Context &ctx, bool original, bool adapter)
{
    if (adapter) {
        void *const memory = ::operator new(Manager::kSize);
        std::memset(memory, 0xcd, Manager::kSize);
        using Construct = Manager *(__fastcall *)(void *, void *);
        const Construct construct =
            original ? ctx.Original<Construct>(0x813be0) : &nTSWorld::cPartitionManagerAdapters::Construct;
        return construct(memory, nullptr);
    }
    return original ? ctx.Original<Manager *(__cdecl *)()>(0x815910)() : Manager::Create();
}

// The class's static helpers: the class id and the room kind / record type tables, in and past their ranges.
void LogStatics(difftest::Context &ctx, Blob &b, bool original)
{
    using Lookup = uint32_t(__stdcall *)(int32_t);
    // The lookups are __stdcall (ret 4); the class id takes nothing.
    b.push_back(original ? ctx.Original<uint32_t(__cdecl *)()>(0x815970)() : Manager::ClassId());
    using KindLookup = int32_t(__stdcall *)(int32_t);
    const KindLookup roomKind = original ? ctx.Original<KindLookup>(0x818680) : &Manager::RoomKindIndex;
    const Lookup roomType = original ? ctx.Original<Lookup>(0x8186b0) : &Manager::RoomResourceType;
    const Lookup graphType = original ? ctx.Original<Lookup>(0x819fd0) : &Manager::GraphResourceType;
    for (int32_t i = -1; i <= 4; ++i) {
        b.push_back(uint32_t(roomKind(i)));
        b.push_back(roomType(i));
    }
    for (int32_t i = -1; i <= 13; ++i) b.push_back(graphType(i));
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    gRng.seed(seed * 13 + 1);
    gCtx = &ctx;
    gOriginal = original;
    svcfx::Globals cells;
    const lotfx::Lot lot = BuildSide(seed, cells);
    lotfx::World world;
    Blob b;
    b.push_back(world.Plant(lot));
    // A loaded or created world posts its changes (cWorldDB::Load / Create set the flag); two seeds in three post.
    world.Db()->mPostMessages = seed % 3 != 0;
    gStandLevel = lot.minLevel;
    LogStatics(ctx, b, original);

    Manager *const mgr = NewManager(ctx, original, seed % 4 == 1); // the adapter seeds
    void *const m = static_cast<nTSWorld::cIPartitionManager *>(mgr);
    gManager = m;
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    b.push_back(Slot<uint32_t>(m, 1));
    DumpManager(b, m); // the constructor's values, before Init
    b.push_back(Slot<bool>(m, 3));
    // Bounds and levels set twice (first to values the constructor's zeros differ from), through the vtable or, on the
    // adapter seeds, through the functions at the slots' RVAs.
    const bool adapters = seed % 4 == 1;
    auto setBounds = [&](int32_t minX, int32_t minY, int32_t maxX, int32_t maxY) {
        if (!adapters) return Slot<void>(m, 5, minX, minY, maxX, maxY);
        using Fn = void(__fastcall *)(Manager *, void *, int32_t, int32_t, int32_t, int32_t);
        (original ? ctx.Original<Fn>(0x818900) : &nTSWorld::cPartitionManagerAdapters::SetBounds)(mgr, nullptr, minX, minY,
                                                                                               maxX, maxY);
    };
    auto setLevels = [&](int32_t minLevel, int32_t maxLevel) {
        if (!adapters) return Slot<void>(m, 6, minLevel, maxLevel);
        using Fn = void(__fastcall *)(Manager *, void *, int32_t, int32_t);
        (original ? ctx.Original<Fn>(0x8188e0) : &nTSWorld::cPartitionManagerAdapters::SetLevels)(mgr, nullptr, minLevel,
                                                                                               maxLevel);
    };
    // Boundary words through both setters, each word in every argument position: the six stored words after each call.
    {
        static constexpr uint32_t kEdges[] = {0,          1,          0xffffffff, 2,          0xfffffffe, 0x7fffffff,
                                              0x80000000, 0x7ffffffe, 0x80000001, 0x7fff,     0x8000,     0xffff,
                                              0x10000,    0xffff8000, 0xffff7fff, 0x00010001, 0x12345678, 0x89abcdef,
                                              0xa5a5a5a5, 0x5a5a5a5a, 0xff00ff00, 0x00ff00ff, 0xfffffff0, 0x0000000f};
        std::vector<uint32_t> words(std::begin(kEdges), std::end(kEdges));
        for (int i = 0; i < 8; ++i) words.push_back(uint32_t(rng()));
        const size_t n = words.size();
        for (size_t i = 0; i < n; ++i) {
            setBounds(int32_t(words[i]), int32_t(words[(i + 1) % n]), int32_t(words[(i + 5) % n]),
                      int32_t(words[(i + 11) % n]));
            setLevels(int32_t(words[(i + 3) % n]), int32_t(words[(i + 7) % n]));
            for (uint32_t off = 0x10; off < 0x28; off += 4) b.push_back(Word(m, off)); // min x/y/level, max x/y/level
        }
    }
    // QueryInterface on the ids it and its base compare against, each plus and minus one, the edges and random ids, with
    // a valid and a null out pointer. A found interface is released again so the count stays where it was.
    {
        static constexpr uint32_t kSpecial[] = {0,          1,          2,          nTSWorld::cIPartitionManager::kIid,
                                                Manager::kClassId, 0xe4fda3d4, 0x7fffffff, 0x80000000, 0xffffffff};
        std::vector<uint32_t> riids;
        for (uint32_t id : kSpecial) riids.insert(riids.end(), {id, id + 1, id - 1, id ^ 0x80000000u});
        for (int i = 0; i < 8; ++i) riids.push_back(uint32_t(rng()));
        for (uint32_t riid : riids) {
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            // Half through the cRZUnknown face at +4, whose slot 0 is the adjustor thunk (0x816c75 on the original side).
            void *const face = rng() % 2 ? m : static_cast<char *>(m) + 4;
            const bool r = Slot<bool>(face, 0, riid, (rng() % 4) ? &out : nullptr);
            b.push_back(r);
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
        }
    }
    setBounds(lot.minX + 3, lot.minY + 5, lot.maxX + 7, lot.maxY + 9);
    setLevels(lot.minLevel - 2, lot.maxLevel + 3);
    DumpManager(b, m);
    setBounds(lot.minX - 1, lot.minY - 1, lot.maxX + 1, lot.maxY + 1);
    setLevels(lot.minLevel, lot.maxLevel);
    // Before the first Rebuild the graphs are null: the queries whose original checks for that answer empty here (the
    // others read the graphs unchecked and are only called after Rebuild). A null name set is ignored at any time.
    {
        const LayerVertex v{float(lot.minX + 1), float(lot.minY + 1), lot.minLevel};
        Edge e{};
        e.level = lot.minLevel;
        e.x0 = lot.minX + 1;
        e.y0 = lot.minY + 1;
        e.x1 = e.x0 + 1;
        e.y1 = e.y0;
        const WallSegment s = SegmentOf(e, false);
        for (unsigned slot : {22u, 55u, 66u}) b.push_back(Slot<uint32_t>(m, slot));
        for (unsigned slot : {24u, 57u, 63u, 68u, 75u}) b.push_back(Slot<uint32_t>(m, slot, &v));
        for (unsigned slot : {25u, 64u, 69u}) b.push_back(Slot<bool>(m, slot, &v));
        for (unsigned slot : {28u, 72u}) b.push_back(Slot<bool>(m, slot, &s));
        uint32_t distinct = 0x5a5a5a5a;
        b.push_back(Slot<uint32_t>(m, 62, &v, &distinct));
        b.push_back(distinct);
        Segment(b, SlotOut<WallSegment>(m, 58, &v, 0u));
        Segment(b, SlotOut<WallSegment>(m, 23, 0u));
        Segment(b, SlotOut<WallSegment>(m, 67, 0u));
        Slot<void>(m, 53, static_cast<nTSWorld::PatternNameSet *>(nullptr));
        // A post replaced by a wall post of another value counts the walls at it (CountWallsWithId, none without
        // graph 7), then removed again.
        for (uint32_t id : {kWallIds[0], kWallIds[1], kWallIds[2]}) b.push_back(Slot<bool>(m, 31, &v, id));
        b.push_back(Slot<bool>(m, 33, &v));
        // Init leaves the adjacency dirty: the first AdjacentRooms rebuilds it with no room-wall graph (none adjacent).
        b.push_back(uint32_t(Slot<const nTSWorld::RoomIdSet *>(m, 85, int16_t(0))->size()));
    }
    Slot<void>(m, 13);
    DumpManager(b, m);

    std::set<Edge> used;                          // every edge a wall was put on (any kind), until removed
    std::vector<Edge> walls[4];                   // named, unnamed, bare, fences
    std::vector<LayerVertex> postsAt;             // vertices posts were set on
    static constexpr unsigned kAdd[4] = {14, 16, 18, 20}, kRemove[4] = {15, 17, 19, 21};
    static const WorldName kNames[] = {{"PatA"}, {"PatB"}, {"PatC"}};
    int32_t levels = lot.maxLevel - lot.minLevel + 1;

    auto randomEdge = [&] {
        Edge e{};
        e.level = lot.minLevel + int32_t(rng() % uint32_t(levels));
        const bool alongX = rng() % 2 != 0;
        e.x0 = lot.minX + 1 + int32_t(rng() % uint32_t(lot.maxX - lot.minX - (alongX ? 1 : 0)));
        e.y0 = lot.minY + 1 + int32_t(rng() % uint32_t(lot.maxY - lot.minY - (alongX ? 0 : 1)));
        e.x1 = e.x0 + (alongX ? 1 : 0);
        e.y1 = e.y0 + (alongX ? 0 : 1);
        const uint32_t shape = rng() % 12;
        if (shape == 0) { // past the bounds the manager was given: every add refuses it
            e.x0 += lot.maxX - lot.minX + 2;
            e.x1 += lot.maxX - lot.minX + 2;
        } else if (shape == 1) { // a diagonal across a cell inside the lot
            e.x0 = lot.minX + 1 + int32_t(rng() % uint32_t(lot.maxX - lot.minX - 1));
            e.y0 = lot.minY + 1 + int32_t(rng() % uint32_t(lot.maxY - lot.minY - 1));
            e.x1 = e.x0 + 1;
            e.y1 = e.y0 + 1;
            if (rng() % 2) std::swap(e.y0, e.y1);
        }
        return e;
    };
    auto anyEdge = [&](int kind) {
        if (kind >= 0 && !walls[kind].empty() && rng() % 3) return walls[kind][rng() % walls[kind].size()];
        if (!used.empty() && rng() % 2) {
            auto it = used.begin();
            std::advance(it, rng() % used.size());
            return *it;
        }
        return randomEdge();
    };
    auto randomVertex = [&] {
        if (!used.empty() && rng() % 4) {
            auto it = used.begin();
            std::advance(it, rng() % used.size());
            const bool second = rng() % 2 != 0;
            return LayerVertex{float(second ? it->x1 : it->x0), float(second ? it->y1 : it->y0), it->level};
        }
        if (!postsAt.empty() && rng() % 3 == 0) return postsAt[rng() % postsAt.size()];
        return LayerVertex{float(lot.minX + 1 + int32_t(rng() % uint32_t(lot.maxX - lot.minX))),
                           float(lot.minY + 1 + int32_t(rng() % uint32_t(lot.maxY - lot.minY))),
                           lot.minLevel + int32_t(rng() % uint32_t(levels))};
    };
    auto randomCell = [&] {
        return worlditer::TileCoord{lot.minX + int32_t(rng() % uint32_t(lot.maxX - lot.minX + 1)),
                                              lot.minY + int32_t(rng() % uint32_t(lot.maxY - lot.minY + 1)),
                                              lot.minLevel + int32_t(rng() % uint32_t(levels))};
    };
    static constexpr uint32_t kBits[] = {1, 2, 4, 8, 0x10, 0x20};
    auto clearWalls = [&] {
        used.clear();
        for (auto &list : walls) list.clear();
        postsAt.clear();
    };
    auto noWalls = [&] { return used.empty(); };
    auto roomIds = [&](int32_t kind) {
        nTSWorld::RoomIdSet rooms;
        Slot<void>(m, 81, kind, &rooms);
        std::vector<int16_t> ids(rooms.begin(), rooms.end());
        return ids;
    };

    for (unsigned step = 0, steps = 20 + rng() % 60; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        const uint32_t op = rng() % 40;
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u %s step %u op %u", seed, original ? "original" : "ours", step, op);
        ctx.Mark(mark);
        b.push_back(0x5e000000u | step << 8 | op);
        switch (op) {
        case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: { // add a wall of a kind
            const int kind = op < 4 ? 0 : int(op - 4);
            Edge e{};
            bool ok = false;
            for (int tries = 0; tries < 10 && !ok; ++tries) {
                e = randomEdge();
                ok = !used.count(e);
            }
            if (!ok) break;
            used.insert(e);
            const WallSegment s = SegmentOf(e, rng() % 2 != 0);
            bool r = false;
            const uint32_t id = kind == 0 ? kWallIds[rng() % std::size(kWallIds)]
                              : kind == 1 ? 0x106u
                              : kind == 2 ? (rng() % 4 ? kBareId : 0x105u)
                                          : kFenceId;
            b.push_back(id);
            if (kind == 0 || kind == 3) {
                const WorldName *na = &kNames[rng() % 3], *nb = &kNames[rng() % 3];
                r = Slot<bool>(m, kAdd[kind], id, na, nb, &s);
            } else {
                r = Slot<bool>(m, kAdd[kind], id, &s);
            }
            b.push_back(r);
            if (r) {
                walls[kind].push_back(e);
                if (!original) ++counts.added[kind];
            }
            break;
        }
        case 8: case 9: case 10: case 11: { // remove a wall of a kind (or a miss)
            const int kind = int(op - 8);
            const bool have = !walls[kind].empty() && rng() % 5;
            const size_t at = have ? rng() % walls[kind].size() : 0;
            const Edge e = have ? walls[kind][at] : anyEdge(-1);
            const WallSegment s = SegmentOf(e, rng() % 2 != 0);
            const bool r = Slot<bool>(m, kRemove[kind], &s);
            b.push_back(r);
            if (r) {
                auto &list = walls[kind];
                list.erase(std::remove_if(list.begin(), list.end(),
                                          [&](const Edge &o) { return !(o < e) && !(e < o); }),
                           list.end());
                used.erase(e);
                if (!original) ++counts.removed[kind];
            }
            break;
        }
        case 12: case 13: { // segment queries
            const Edge e = anyEdge(int(rng() % 4));
            const WallSegment s = SegmentOf(e, rng() % 2 != 0);
            static constexpr unsigned kBool[] = {28, 30, 41, 44, 45, 72};
            for (unsigned slot : kBool) b.push_back(Slot<bool>(m, slot, &s));
            // The getters of a kind's segment read the wall without checking it is there (the original): each runs
            // after its kind's Has.
            static constexpr unsigned kSeg[][2] = {{28, 29}, {45, 46}, {72, 73}};
            for (const auto &pair : kSeg)
                if (Slot<bool>(m, pair[0], &s)) Segment(b, SlotOut<WallSegment>(m, pair[1], &s));
            Segment(b, SlotOut<WallSegment>(m, 49, &s));
            b.push_back(Slot<uint32_t>(m, 50, &s));
            b.push_back(Slot<uint32_t>(m, 74, &s));
            String(b, SlotOut<WorldName>(m, 51, &s).text);
            String(b, SlotOut<WorldName>(m, 52, &s).text);
            if (!original && Slot<bool>(m, 44, &s)) ++counts.records;
            break;
        }
        case 14: case 15: { // vertex queries
            const LayerVertex v = randomVertex();
            static constexpr unsigned kCount[] = {24, 57, 68, 75, 63};
            uint32_t best = 0;
            for (unsigned slot : kCount) {
                b.push_back(Slot<uint32_t>(m, slot, &v));
                if (slot == 63) best = b.back();
            }
            if (!original && best) ++counts.best;
            // GetPostId of a vertex without a post answers the map head's unwritten value (ORIGINAL-BUG in
            // cVertexLayer.cpp): only on a post.
            if (Slot<bool>(m, 59, &v)) b.push_back(Slot<uint32_t>(m, 65, &v));
            static constexpr unsigned kBool[] = {25, 42, 59, 64, 69};
            for (unsigned slot : kBool) b.push_back(Slot<bool>(m, slot, &v));
            uint32_t distinct = 0x5a5a5a5a;
            b.push_back(Slot<uint32_t>(m, 62, &v, &distinct));
            b.push_back(distinct);
            const uint32_t edges = Slot<uint32_t>(m, 57, &v);
            for (uint32_t i = 0; i <= edges; ++i) Segment(b, SlotOut<WallSegment>(m, 58, &v, i)); // one past: none
            break;
        }
        case 16: { // cell and cell-edge queries
            const auto cell = randomCell();
            b.push_back(Slot<bool>(m, 26, &cell));
            b.push_back(Slot<bool>(m, 47, &cell));
            b.push_back(Slot<bool>(m, 48, &cell));
            b.push_back(Slot<bool>(m, 70, &cell));
            const worlditer::TileCoordBit edge{cell.x, cell.y, cell.level, kBits[rng() % 6]};
            b.push_back(Slot<bool>(m, 27, &edge));
            b.push_back(Slot<bool>(m, 43, &edge));
            b.push_back(Slot<bool>(m, 71, &edge));
            break;
        }
        case 17: { // indexed walls
            const uint32_t fences = Slot<uint32_t>(m, 22), unnamed = Slot<uint32_t>(m, 66);
            // One past each count: no segment.
            for (uint32_t i = 0; i <= fences; ++i) Segment(b, SlotOut<WallSegment>(m, 23, i));
            for (uint32_t i = 0; i <= unnamed; ++i) Segment(b, SlotOut<WallSegment>(m, 67, i));
            break;
        }
        case 18: case 19: case 20: { // posts
            const LayerVertex v = randomVertex();
            const uint32_t id = rng() % 3 ? kWallIds[rng() % std::size(kWallIds)] : kFenceId;
            static constexpr unsigned kPostOps[] = {31, 32, 33, 34, 35};
            const unsigned slot = kPostOps[rng() % 5];
            b.push_back(slot);
            b.push_back(id);
            if (slot == 34) {
                Slot<void>(m, 34, &v);
            } else if (slot == 33) {
                const bool r = Slot<bool>(m, 33, &v);
                b.push_back(r);
                if (r && !original) ++counts.postsRemoved;
            } else {
                const bool r = Slot<bool>(m, slot, &v, id);
                b.push_back(r);
                if (r && slot != 32) {
                    postsAt.push_back(v);
                    if (!original) ++counts.posts;
                }
                if (r && slot == 32 && !original) ++counts.postsRemoved;
            }
            break;
        }
        case 21: { // prune the posts
            nTSWorld::LayerVertexList pruned;
            b.push_back(Slot<bool>(m, 61, &pruned));
            b.push_back(uint32_t(pruned.size()));
            for (const LayerVertex &v : pruned) {
                b.push_back(Bits(v.x));
                b.push_back(Bits(v.y));
                b.push_back(uint32_t(v.level));
            }
            break;
        }
        case 22: case 23: { // patterns
            const bool fence = op == 23;
            const int kind = fence ? 3 : 0;
            const bool miss = walls[kind].empty() || rng() % 4 == 0; // a segment without a wall of the kind
            const Edge e = miss ? anyEdge(-1) : walls[kind][rng() % walls[kind].size()];
            const WallSegment s = SegmentOf(e, rng() % 2 != 0);
            const WorldName *name = &kNames[rng() % 3];
            b.push_back(Slot<bool>(m, fence ? 37 : 36, name, &s));
            if (!original) ++counts.patterns;
            break;
        }
        case 24: { // the pattern names in use
            nTSWorld::PatternNameSet names;
            Slot<void>(m, 53, &names);
            b.push_back(uint32_t(names.size()));
            for (const char *n : names) String(b, n);
            Slot<void>(m, 53, static_cast<nTSWorld::PatternNameSet *>(nullptr)); // ignored, also with names in use
            for (const WorldName &n : kNames) b.push_back(Slot<bool>(m, 54, &n));
            // Both pattern maps ignore a null name (the original checks it before the lookup): the map sizes after.
            for (uint32_t off : {0x7cu, 0x8cu}) {
                auto *const map = static_cast<nTSWorld::cStringMap *>(WordPtr(m, off));
                using Fn = void(__fastcall *)(nTSWorld::cStringMap *, void *, const char *);
                (original ? ctx.Original<Fn>(0x814b40) : &nTSWorld::cStringMapAdapters::AddUse)(map, nullptr, nullptr);
                (original ? ctx.Original<Fn>(0x8176e0) : &nTSWorld::cStringMapAdapters::RemoveUse)(map, nullptr,
                                                                                                  nullptr);
                b.push_back(Word(map, 0x14)); // mUses' size
                b.push_back(Word(map, 0x1c)); // mNames' size
            }
            break;
        }
        case 25: case 26: { // rooms
            const int32_t kind = int32_t(rng() % 3);
            const std::vector<int16_t> ids = roomIds(kind);
            b.push_back(uint32_t(ids.size()));
            for (int16_t id : ids) b.push_back(uint16_t(id));
            const int16_t room = !ids.empty() && rng() % 4 ? ids[rng() % ids.size()] : int16_t(rng() % 6);
            nTSWorld::QuadrantList tiles;
            Slot<void>(m, 76, room, &tiles, kind);
            b.push_back(uint32_t(tiles.size()));
            for (const TileQuadrant &q : tiles) Quadrant(b, q);
            Quadrant(b, SlotOut<TileQuadrant>(m, 77, room, kind));
            Quadrant(b, SlotOut<TileQuadrant>(m, 78, room, kind));
            const auto cell = randomCell();
            const TileQuadrant q{cell.x, cell.y, cell.level, uint8_t(1u << (rng() % 4))};
            b.push_back(uint16_t(Slot<int16_t>(m, 79, &q, kind, rng() % 2 != 0)));
            const float pos[3] = {float(cell.x) + float(rng() % 8) / 8.0f, float(cell.y) + float(rng() % 8) / 8.0f,
                                  float(cell.level)};
            int32_t posLevel = cell.level;
            float position[3] = {pos[0], pos[1], 0.0f};
            std::memcpy(&position[2], &posLevel, 4);
            b.push_back(uint16_t(Slot<int16_t>(m, 80, static_cast<const float *>(position), kind, rng() % 2 != 0)));
            nTSWorld::RoomIdSet onLevel;
            Slot<void>(m, 82, cell.level, kind, &onLevel);
            b.push_back(uint32_t(onLevel.size()));
            for (int16_t id : onLevel) b.push_back(uint16_t(id));
            if (!original && !ids.empty()) ++counts.rooms;
            break;
        }
        case 27: { // adjacency (room kind 2) and the room broadcast
            if (rng() % 3 == 0) Slot<void>(m, 38);
            const std::vector<int16_t> ids = roomIds(2);
            const int16_t room = !ids.empty() && rng() % 4 ? ids[rng() % ids.size()] : int16_t(rng() % 6);
            const nTSWorld::RoomIdSet *next = Slot<const nTSWorld::RoomIdSet *>(m, 85, room);
            b.push_back(next != nullptr);
            if (next) {
                b.push_back(uint32_t(next->size()));
                for (int16_t id : *next) b.push_back(uint16_t(id));
                if (!original && !next->empty()) ++counts.adjacent;
            }
            // A named wall removed with the adjacency clean: the removal marks it dirty again (also for an id the
            // catalog does not know).
            if (!walls[0].empty() && rng() % 2) {
                const size_t at = rng() % walls[0].size();
                const Edge e = walls[0][at];
                const WallSegment s = SegmentOf(e, rng() % 2 != 0);
                const bool r = Slot<bool>(m, 15, &s);
                b.push_back(r);
                if (r) {
                    walls[0].erase(walls[0].begin() + std::ptrdiff_t(at));
                    used.erase(e);
                }
            }
            break;
        }
        case 28: { // regions
            const uint32_t key = 1 + rng() % 4;
            if (rng() % 2) {
                PartitionRegion r{};
                r.minX = float(lot.minX) + float(rng() % 8) / 4.0f;
                r.minY = float(lot.minY) + float(rng() % 8) / 4.0f;
                r.unused = float(rng() % 5);
                r.maxX = r.minX + 1.0f + float(rng() % 4);
                r.maxY = r.minY + 1.0f + float(rng() % 4);
                r.height = float(rng() % 9) / 2.0f;
                Slot<void>(m, 39, key, &r, rng() % 3 != 0);
                if (!original) ++counts.regions;
            }
            const float offset[2] = {float(rng() % 5) - 2.0f, float(rng() % 5) - 2.0f};
            float out[8];
            std::fill(std::begin(out), std::end(out), -7.0f);
            b.push_back(Slot<bool>(m, 83, key, static_cast<const float *>(offset), static_cast<float *>(out)));
            for (float f : out) b.push_back(Bits(f));
            b.push_back(Bits(Slot<float>(m, 84, key)));
            break;
        }
        case 29: { // GraphForKind
            const int32_t kind = int32_t(rng() % 14) - 1;
            void *const graph = Slot<void *>(m, 40, kind);
            uint32_t index = graph ? 0xbad : 0xffff;
            for (uint32_t g = 0; g < 12; ++g)
                if (graph && WordPtr(m, 0x3c + 4 * g) == graph) index = g;
            b.push_back(index);
            break;
        }
        case 30: { // RepostWalls
            Slot<void>(m, 86, int32_t(rng() % 12));
            if (!original) ++counts.reposted;
            break;
        }
        case 31: { // RemoveRaisedWalls
            const uint32_t before = Slot<uint32_t>(m, 55);
            gRaisedSalt = rng() | 1;
            Slot<void>(m, 87);
            gRaisedSalt = 0;
            if (!original && Slot<uint32_t>(m, 55) < before) ++counts.raisedRemoved;
            // The test's lists keep the removed walls' edges as used (no wall is added there again).
            walls[0].clear();
            break;
        }
        case 32: { // Write
            b.push_back(Slot<bool>(m, 7, reinterpret_cast<void *>(uintptr_t(0x0f11e000u))));
            if (!original) ++counts.writes;
            break;
        }
        case 33: { // Read
            b.push_back(Slot<bool>(m, 8, reinterpret_cast<void *>(uintptr_t(0x0f11e000u))));
            postsAt.clear();
            if (!original) ++counts.reads;
            break;
        }
        case 34: { // Restart or Reset, then Rebuild
            const bool restart = rng() % 2 != 0;
            b.push_back(Slot<bool>(m, restart ? 9 : 10));
            DumpManager(b, m);
            Slot<void>(m, 13);
            clearWalls();
            if (!original) ++(restart ? counts.restarts : counts.resets);
            break;
        }
        case 35: { // ShiftLevels / SetLevelCount without walls, then Rebuild
            if (!noWalls() || levels < 2) break;
            if (rng() % 2) Slot<void>(m, 11, int32_t(rng() % 2) ? 1 : -1, rng() % 2 != 0);
            else Slot<void>(m, 12, int32_t(1 + rng() % uint32_t(levels - 1)));
            DumpManager(b, m);
            Slot<void>(m, 13);
            clearWalls();
            if (!original) ++counts.shifted;
            break;
        }
        case 36: { // QueryInterface
            static constexpr uint32_t kIids[] = {1, nTSWorld::cIPartitionManager::kIid, Manager::kClassId, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            const bool r = Slot<bool>(m, 0, kIids[rng() % 4], &out);
            b.push_back(r);
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 37: { // AddRef / Release
            b.push_back(Slot<uint32_t>(m, 1));
            b.push_back(Slot<uint32_t>(m, 2));
            break;
        }
        default: { // more adds of named walls and fences
            Edge e = randomEdge();
            if (used.count(e)) break;
            used.insert(e);
            const WallSegment s = SegmentOf(e, false);
            const bool fence = op == 39;
            const uint32_t id = fence ? kFenceId : kWallIds[rng() % std::size(kWallIds)];
            const bool r = Slot<bool>(m, fence ? 20 : 14, id, &kNames[rng() % 3], &kNames[rng() % 3], &s);
            b.push_back(r);
            if (r) walls[fence ? 3 : 0].push_back(e);
            break;
        }
        }
        DumpManager(b, m);
    }
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 8192);
        difftest::FreeRecorder freed;
        if (rng() % 2) { // half the seeds call Shutdown (slot 4) first, then dump the cleared members
            b.push_back(Slot<bool>(m, 4));
            DumpManager(b, m);
        }
        b.push_back(Slot<uint32_t>(m, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(mgr);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        static size_t sizes[8192];
        const size_t n = freed.SortedSizes(sizes, 8192);
        b.push_back(uint32_t(n));
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    gManager = nullptr;
    world.Drop();
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(World_PartitionManager, 0x815910)
{
    // Also reached: the constructor 0x813be0, the destructor 0x813e40, QueryInterface 0x816c40, GetGZCLSID 0x815970,
    // every slot 3..87 (cPartitionManager.h), the helpers AddNamedWall 0x814d60, AddToPartitions 0x814f00,
    // CreateGraphs 0x815e50, ReadLegacyGraph 0x816460, CountWallsWithId 0x8168e0, RemoveFromPartitions 0x8183d0,
    // RebuildAdjacency 0x8198d0, FenceName 0x819700, WallName 0x81a480, SwapFencePattern 0x819cc0, SwapWallPattern
    // 0x819cf0, WallSectionOnCellEdge 0x819db0, RoomKindIndex 0x818680, RoomResourceType 0x8186b0, GraphResourceType
    // 0x819fd0; cWallLayer::Set 0x820080; cStringMap AddUse 0x814b40, RemoveUse 0x8176e0.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kPersistCell, 0);
    shape::CodePatch rand{0x83c90au, shape::CodeOf(&StandRand)};
    shape::StandIn raised{0x7e2050u, &worldheights::SegmentOnDeckFoundation, &StandWallIsRaised};
    shape::StandIn roomBehind{0x7f2340u, &worldstructure::RoomBehindWall, &StandRoomBehindWall};
    shape::StandIn wallAt{0x7e2db0u, &worldwalls::NearestWallSegmentOnGround, &StandWallAtPoint};
    Counts counts;
    constexpr uint32_t kSeeds = 600;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "partition manager", seed)) {
            size_t at = 0, from = 0;
            while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
            for (size_t i = 0; i < at; ++i)
                if ((a[i] & 0xff000000u) == 0x5e000000u) from = i;
            ctx.Fail("first difference at word %zu: step %u op %u, %zu words after its marker", at,
                     (a[from] >> 8) & 0xffffu, a[from] & 0xffu, at - from);
            for (size_t i = 0; i < a.size(); ++i)
                if ((a[i] & 0xff000000u) == 0x5e000000u)
                    std::fprintf(stderr, "PM step %u op %u\n", (a[i] >> 8) & 0xffffu, a[i] & 0xffu);
            for (size_t i = at > 90 ? at - 90 : 0; i < at + 40 && i < a.size() && i < b.size(); ++i)
                std::fprintf(stderr, "PM %zu %08x %08x\n", i - from, a[i], b[i]);
            break;
        }
    }
    std::fprintf(stderr,
                 "PM coverage: added %u/%u/%u/%u removed %u/%u/%u/%u posts %u/%u patterns %u reads %u writes %u "
                 "reposted %u raised %u rooms %u adjacent %u regions %u shifted %u restarts %u resets %u records %u "
                 "best %u freed %u\n",
                 counts.added[0], counts.added[1], counts.added[2], counts.added[3], counts.removed[0], counts.removed[1],
                 counts.removed[2], counts.removed[3], counts.posts, counts.postsRemoved, counts.patterns, counts.reads,
                 counts.writes, counts.reposted, counts.raisedRemoved, counts.rooms, counts.adjacent, counts.regions,
                 counts.shifted, counts.restarts, counts.resets, counts.records, counts.best, counts.freedAll);
    if (counts.freedAll < kSeeds) ctx.Fail("coverage: freed %u of %u", counts.freedAll, kSeeds);
}
