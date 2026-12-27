// Differential tests of nTSSG::cObject's footprint (primary slots 9 and 10) and its helpers (lane 261126s;
// src/sg/cObjectFootprint.h): each body called at its RVA and against ours, on an object both sides build alike.
//
// The object is 0x180 bytes of seeded words with the members the bodies read planted: the vbtable (+4, its third word
// aimed at the face fake), mSegmentsBuilt (+0x80), the segments (+0xbc, a vector of 24-byte rects in a block from operator new) and
// their names (+0xc8, a vector of cRZString). Fakes: the face (cIObject: GetOwner), the owner (cTSObject: its multi-tile
// face and tree owner) and the hosts' main objects (cTSObject: attribute table, footprint tiles), the tracker and its
// hosts, the attribute table, the tree owner, the world DB (cell 0x10cc45c) and its partitions, the scene-graph system
// (cell 0x10cc458), its wall and fence managers. Stand-ins (both sides, tests/code_patch.h): worldobjects::IsPlaced
// 0x7e3520, worldcatalog::IsKind1Or3 0x7ef760 and IsKind3 0x7ef7b0 (a kind for each id: id % 5), the loading
// cTSString constructor 0x1d0df0 (the name text seeded) and FormatSegmentName 0x26b190 and ours (tested on its own in
// tests/sg_object_segment_name.cpp; the stand-in builds a name from the rect); the game's new and delete
// (0x824632, 0x824624, 0x82540f) to ours, so that the vectors each side grows are one heap's. RotateRect, OffsetRect,
// CanonicalSegment, SegmentLess and PositionToFloats are the image's code on the original side and ours on the other.
// Each case notes the fakes' calls, the reference counts and every word of the object after the call (the vectors'
// pointers as element counts from their first element), the segments' rects and the names' texts.
//
// ConnectPoints (0x269d90) takes a std::set the caller built, whose node layout is the image's toolchain's on the
// original side and ours on the other: it is run through its only callers, PlaceFootprint and UnplaceFootprint (cases
// 6 and 7, every set of 0 to 5 segments with shared and repeated end points), not called directly. RemovePost and
// RestorePost are called directly (cases 3 and 4) and through ConnectPoints. A canonical fence segment is a tile edge
// with two distinct corners, except past 2^24 where the corners round to one float: such far-out rects are planted
// (beyond what a lot reaches) so that ConnectPoints' one-segment case shows. Cases 2-4 sometimes have no world DB (the
// cell and the service global 0x10c9378 empty).
//
// Arities (the image's callers and producers): cIObject 120 GetOwner (0); cTSObject 64 GetAttributeTable (0), 89
// GetTreeOwner (0), 161 GetFootprintTileCount (0), 169 GetFootprintTileRect (2); AttributeTable 3 GetFlags (1);
// TreeOwner 11 GetGroupId (0); ObjectTracker 6 GetHost (0); ObjectTrackerHost 7 GetNextHost (0), 8 GetTilePosition (3),
// 11 GetMainObject (0); cIWorldDB 39 GetPartitions (0); cIPartitionManager 44 HasWallSegment (1), 50 GetWallId (1), 59
// HasPost (1), 65 GetPostId (1); cITSSGSystem 34 GetWallManager (0), 35 GetFenceManager (0); cIWallManager 17
// SetSegmentCutout (3); cIFenceManager 8 RestoreFenceSegment (2), 9 RemoveFenceSegment (1), 10 RestoreFencePost (2), 11
// RemoveFencePost (1).
//
// Narrowings (demands beyond what the original handles or determines):
//   BuildSegments: an owner with the multi-tile face has a first host (used unchecked: ORIGINAL-BUG in the source) and
//   its hosts end (no host is its own next one: the original walks it forever). PlaceFootprint and UnplaceFootprint:
//   the world DB has partitions (used unchecked). The vectors' capacities are not compared (the growth policy is each
//   toolchain's library, not the original's code); their sizes and contents are.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/cRZString.h"
#include "sg/cObjectFootprint.h"
#include "ts/cTSString.h"
#include "world/WorldCatalog.h"
#include "world/WorldObjectQueries.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using F = nTSSG::cObjectFootprintBodies;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;
constexpr Slot kQuery{2, Ret::Int, true, "QueryInterface", "ua"};
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// cIObject (the object's face): 120 GetOwner.
constexpr At kFaceAt[] = {{120, {0, Ret::Int, true, "GetOwner", ""}}};
constexpr auto kFaceSlots = Plain<124>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 124, kFaceSlots.data(), false, kDeclared};
// ifaces::cTSObject (the owner, the hosts' main objects).
constexpr At kObjectAt[] = {
    {0, kQuery},
    {1, kAddRef},
    {2, kRelease},
    {64, {0, Ret::Int, true, "GetAttributeTable", ""}},
    {89, {0, Ret::Int, true, "GetTreeOwner", ""}},
    {161, {0, Ret::Int, true, "GetFootprintTileCount", ""}},
    {169, {2, Ret::Int, true, "GetFootprintTileRect", "au"}},
};
constexpr auto kObjectSlots = Plain<190>(kObjectAt);
constexpr drawfx::Iface kObject{"cTSObject", 190, kObjectSlots.data(), false, kDeclared};
// AttributeTable: 3 GetFlags.
constexpr At kAttributesAt[] = {{3, {1, Ret::Int, true, "GetFlags", "u"}}};
constexpr auto kAttributesSlots = Plain<8>(kAttributesAt);
constexpr drawfx::Iface kAttributes{"AttributeTable", 8, kAttributesSlots.data(), false, kDeclared};
// TreeOwner: 11 GetGroupId.
constexpr At kTreeOwnerAt[] = {{11, {0, Ret::Int, true, "GetGroupId", ""}}};
constexpr auto kTreeOwnerSlots = Plain<14>(kTreeOwnerAt);
constexpr drawfx::Iface kTreeOwner{"TreeOwner", 14, kTreeOwnerSlots.data(), false, kDeclared};
// ObjectTracker: 6 GetHost.
constexpr At kTrackerAt[] = {{1, kAddRef}, {2, kRelease}, {6, {0, Ret::Int, true, "GetHost", ""}}};
constexpr auto kTrackerSlots = Plain<8>(kTrackerAt);
constexpr drawfx::Iface kTracker{"ObjectTracker", 8, kTrackerSlots.data(), false, kDeclared};
// ObjectTrackerHost: 7 GetNextHost, 8 GetTilePosition (y, x, level outs), 11 GetMainObject.
constexpr At kHostAt[] = {{1, kAddRef},
                          {2, kRelease},
                          {7, {0, Ret::Int, true, "GetNextHost", ""}},
                          {8, {3, Ret::Int, true, "GetTilePosition", "aaa"}},
                          {11, {0, Ret::Int, true, "GetMainObject", ""}}};
constexpr auto kHostSlots = Plain<14>(kHostAt);
constexpr drawfx::Iface kHost{"ObjectTrackerHost", 14, kHostSlots.data(), false, kDeclared};
// nTSWorld::cIWorldDB: 39 GetPartitions.
constexpr At kWorldAt[] = {{39, {0, Ret::Int, true, "GetPartitions", ""}}};
constexpr auto kWorldSlots = Plain<56>(kWorldAt);
constexpr drawfx::Iface kWorld{"cIWorldDB", 56, kWorldSlots.data(), false, kDeclared};
// cIPartitionManager: 44 HasWallSegment, 50 GetWallId (segment), 59 HasPost, 65 GetPostId (point).
constexpr At kPartitionsAt[] = {{44, {1, Ret::Int, true, "HasWallSegment", "F6"}},
                                {50, {1, Ret::Int, true, "GetWallId", "F6"}},
                                {59, {1, Ret::Int, true, "HasPost", "F3"}},
                                {65, {1, Ret::Int, true, "GetPostId", "F3"}}};
constexpr auto kPartitionsSlots = Plain<88>(kPartitionsAt);
constexpr drawfx::Iface kPartitions{"cIPartitionManager", 88, kPartitionsSlots.data(), false, kDeclared};
// cITSSGSystem: 34 GetWallManager, 35 GetFenceManager.
constexpr At kSystemAt[] = {{34, {0, Ret::Int, true, "GetWallManager", ""}},
                            {35, {0, Ret::Int, true, "GetFenceManager", ""}}};
constexpr auto kSystemSlots = Plain<60>(kSystemAt);
constexpr drawfx::Iface kSystem{"cITSSGSystem", 60, kSystemSlots.data(), false, kDeclared};
// cIWallManager: 17 SetSegmentCutout (segment, name, flags).
constexpr At kWallsAt[] = {{17, {3, Ret::Int, true, "SetSegmentCutout", "F6su"}}};
constexpr auto kWallsSlots = Plain<20>(kWallsAt);
constexpr drawfx::Iface kWalls{"cIWallManager", 20, kWallsSlots.data(), false, kDeclared};
// cIFenceManager: 8 RestoreFenceSegment (segment, wall id), 9 RemoveFenceSegment, 10 RestoreFencePost (point, post
// id), 11 RemoveFencePost.
constexpr At kFencesAt[] = {{8, {2, Ret::Int, true, "RestoreFenceSegment", "F6W1"}},
                            {9, {1, Ret::Int, true, "RemoveFenceSegment", "F6"}},
                            {10, {2, Ret::Int, true, "RestoreFencePost", "F3W1"}},
                            {11, {1, Ret::Int, true, "RemoveFencePost", "F3"}}};
constexpr auto kFencesSlots = Plain<14>(kFencesAt);
constexpr drawfx::Iface kFences{"cIFenceManager", 14, kFencesSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kVbptr = 4, kM80 = 0x80, kSegments = 0xbc, kStrings = 0xc8;
constexpr uint32_t kSystemCell = 0x10cc458, kWorldDbCell = 0x10cc45c, kServiceObjectCell = 0x10c9378;
constexpr uint32_t kMultiTileIid = 0x5a6216f6;
constexpr unsigned kHosts = 3, kAnswers = 12, kMaxSegments = 6;
constexpr size_t kSegmentSize = 24;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
};

struct World {
    Object object;
    int32_t vbtable[3];
    Fake face, owner, mains[kHosts], attributes, treeOwner, tracker, hosts[kHosts], world, partitions, system, walls,
        fences;
    uint32_t placed;
    const char *nameText;
    // The partitions' answers, in call order: wall segment, wall id, post, post id.
    uint32_t hasWall[kAnswers], wallIds[kAnswers], hasPost[kAnswers], postIds[kAnswers];
    unsigned hasWallAt, wallIdAt, hasPostAt, postIdAt;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it (the callers read al).
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999.983f;
    }
}
uint32_t Pick(std::mt19937 &rng, const uint32_t *list, size_t n) { return list[rng() % n]; }
// A level as an int word: mostly small, sometimes anything.
uint32_t LevelBits(std::mt19937 &rng)
{
    static const uint32_t kLevels[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u, 0x7fffffffu};
    return rng() % 5 ? uint32_t(rng() % 4) : Pick(rng, kLevels, std::size(kLevels));
}
// An id for the catalog stand-ins (kind id % 5): small ones of every kind, their neighbours, anything.
uint32_t CatalogId(std::mt19937 &rng) { return rng() % 4 ? uint32_t(rng() % 10) : Word(rng); }
// A point (x, y, level bits) on a small grid, so that segments share end points.
void GridPoint(std::mt19937 &rng, float *p)
{
    p[0] = float(int(rng() % 3)) * 10.0f;
    p[1] = float(int(rng() % 3)) * 10.0f;
    reinterpret_cast<uint32_t *>(p)[2] = rng() % 4 ? 0u : rng() % 2;
    if (rng() % 16 == 0) p[0] = -0.0f;
}
void GridRect(std::mt19937 &rng, float *r)
{
    GridPoint(rng, r);
    GridPoint(rng, r + 3);
    if (rng() % 8 == 0)
        for (int k = 0; k < 6; ++k) r[k] = k % 3 == 2 ? std::bit_cast<float>(LevelBits(rng)) : Finite(rng);
    // Far out (beyond 2^24, the float spacing over 1): a tile edge's two corners can round to one point, the only
    // way a canonical fence segment has both ends equal (ConnectPoints' one-segment case). No lot reaches it.
    if (rng() % 32 == 0)
        for (int k = 0; k < 6; ++k)
            if (k % 3 != 2) r[k] = float(int(0x1000000 + rng() % 64)) * (rng() % 2 ? 1.0f : -1.0f);
}

// ---- fake handlers ----
uint32_t Next(const uint32_t *list, unsigned &at)
{
    const uint32_t answer = list[at < kAnswers ? at : kAnswers - 1];
    ++at;
    return answer;
}
uint32_t HasWall(Fake &, const uint32_t *) { return Next(gw.hasWall, gw.hasWallAt); }
uint32_t WallId(Fake &, const uint32_t *) { return Next(gw.wallIds, gw.wallIdAt); }
uint32_t HasPost(Fake &, const uint32_t *) { return Next(gw.hasPost, gw.hasPostAt); }
uint32_t PostId(Fake &, const uint32_t *) { return Next(gw.postIds, gw.postIdAt); }
// GetTilePosition (y, x, level outs): value[0..2].
uint32_t TilePosition(Fake &self, const uint32_t *args)
{
    for (int k = 0; k < 3; ++k) *reinterpret_cast<uint32_t *>(uintptr_t(args[k])) = self.value[k];
    return 0;
}
// GetFootprintTileRect (out, index): value[0..5] the first tile's rect, each later tile moved by its index; the out
// answered.
uint32_t TileRect(Fake &self, const uint32_t *args)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(args[0]));
    for (int k = 0; k < 6; ++k) out[k] = std::bit_cast<float>(self.value[k]);
    out[0] += float(int32_t(args[1])) * 10.0f;
    out[3] += float(int32_t(args[1])) * 10.0f;
    return args[0];
}

// ---- stand-ins (both sides) ----
bool __cdecl StandPlaced(ifaces::cTSObject *object)
{
    drawfx::Note("IsPlaced", P(object));
    return object && (gw.placed & 0xff); // as worldobjects::IsPlaced: none is not placed
}
uint32_t Kind(const uint32_t *id) { return *id % 5; }
uint32_t __cdecl StandKind1Or3(const uint32_t *id)
{
    drawfx::Note("IsKind1Or3", *id);
    return (Kind(id) == 1 || Kind(id) == 3 ? 1u : 0u) | (*id & 0x7f00u);
}
uint32_t __cdecl StandKind3(const uint32_t *id)
{
    drawfx::Note("IsKind3", *id);
    return (Kind(id) == 3 ? 1u : 0u) | (*id & 0x7f00u);
}
cTSString *__fastcall StandConstruct(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                     uint32_t loadFlags, uint32_t resourceType)
{
    drawfx::Note("cTSString", {table & 0xffff, entry & 0xffff, group, loadFlags & 0xff, resourceType});
    self->ConstructEmpty();
    self->mString.mString.assign(gw.nameText);
    return self;
}
void __fastcall StandFormat(void *object, void *, const float *rect, const char *name, cIGZString *outFace)
{
    cRZString *const out = reinterpret_cast<cRZString *>(outFace);
    drawfx::Call c;
    c.note = "FormatSegmentName";
    c.words.push_back(P(object));
    for (int k = 0; k < 6; ++k) c.words.push_back(Bits(rect[k]));
    c.text = std::string(name) + '\x1f';
    drawfx::gLog.push_back(std::move(c));
    char suffix[32];
    std::snprintf(suffix, sizeof suffix, "_%08x_%08x", Bits(rect[0]) ^ Bits(rect[4]), Bits(rect[1]) ^ Bits(rect[3]));
    out->mString.assign(std::string(name) + suffix);
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    w.face.Reset<kFace>(100);
    w.owner.Reset<kObject>(101);
    for (unsigned i = 0; i < kHosts; ++i) w.mains[i].Reset<kObject>(110 + i);
    w.attributes.Reset<kAttributes>(102);
    w.treeOwner.Reset<kTreeOwner>(103);
    w.tracker.Reset<kTracker>(104);
    for (unsigned i = 0; i < kHosts; ++i) w.hosts[i].Reset<kHost>(120 + i);
    w.world.Reset<kWorld>(105);
    w.partitions.Reset<kPartitions>(106);
    w.system.Reset<kSystem>(107);
    w.walls.Reset<kWalls>(108);
    w.fences.Reset<kFences>(109);
    w.hasWallAt = w.wallIdAt = w.hasPostAt = w.postIdAt = 0;
    cells.Set(kSystemCell, P(&w.system));
    cells.Set(kWorldDbCell, P(&w.world));
    cells.Set(kServiceObjectCell, 0u); // an empty world cell then stays empty (no service to ask)
}

// The world's answers: the managers, the partitions (or none) and their answers in call order.
void PlantWorld(std::mt19937 &rng, bool partitionsAlways)
{
    World &w = gw;
    w.system.Returns(34, P(&w.walls));
    w.system.Returns(35, P(&w.fences));
    w.world.Returns(39, partitionsAlways || rng() % 6 ? P(&w.partitions) : 0u);
    w.partitions.On(44, HasWall);
    w.partitions.On(50, WallId);
    w.partitions.On(59, HasPost);
    w.partitions.On(65, PostId);
    const bool mostlyWalls = rng() % 2;
    for (unsigned i = 0; i < kAnswers; ++i) {
        w.hasWall[i] = ByteWord(rng, rng() % 5 || mostlyWalls ? AnyBool(rng) | 1u : 0u);
        w.wallIds[i] = CatalogId(rng);
        w.hasPost[i] = ByteWord(rng, rng() % 4 ? AnyBool(rng) | 1u : 0u);
        w.postIds[i] = CatalogId(rng);
    }
}

// The multi-tile owner: 1..3 hosts (narrowing: at least one, and the chain ends), each with a tile position and a
// main object with 0..3 footprint tiles (or a count that is not positive).
void PlantMultiTile(std::mt19937 &rng)
{
    World &w = gw;
    Fake &owner = w.owner;
    owner.AddFace(kMultiTileIid, w.tracker);
    owner.Returns(89, P(&w.treeOwner));
    w.treeOwner.Returns(11, Word(rng));
    const unsigned count = 1 + rng() % kHosts;
    w.tracker.Returns(6, P(&w.hosts[0]));
    static const uint32_t kTileCounts[] = {0, 1, 1, 2, 3, 0xffffffffu, 0x80000000u};
    static const uint32_t kFlags[] = {0, 1, 0x84, 0xffff, 0xfffe, 0x10000, 0xffffffffu};
    for (unsigned i = 0; i < kHosts; ++i) {
        Fake &h = w.hosts[i];
        h.Returns(7, i + 1 < count ? P(&w.hosts[i + 1]) : 0u);
        h.On(8, TilePosition);
        for (unsigned k = 0; k < 2; ++k) h.value[k] = rng() % 4 ? uint32_t(int(rng() % 9) - 4) : Word(rng) & 0x7fff;
        h.value[2] = rng() % 4 ? rng() % 4 : Word(rng);
        h.Returns(11, P(&w.mains[i]));
        Fake &m = w.mains[i];
        m.Returns(64, P(&w.attributes));
        m.Returns(161, Pick(rng, kTileCounts, std::size(kTileCounts)));
        m.On(169, TileRect);
        float rect[6];
        GridRect(rng, rect);
        for (int k = 0; k < 6; ++k) m.value[k] = Bits(rect[k]);
    }
    w.attributes.Returns(3, rng() % 4 ? Pick(rng, kFlags, std::size(kFlags)) : Word(rng));
}

const char *const kNames[] = {"", "", "Fence", "a_longer_object_name_past_the_buffer", "x"};

void FillObject(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 0; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    // The vbtable: its third word aims the face at the face fake.
    w.vbtable[0] = -4;
    w.vbtable[1] = int32_t(Word(rng));
    w.vbtable[2] = int32_t(P(&w.face) - P(o.bytes + kVbptr));
    At32<const int32_t *>(o, kVbptr) = w.vbtable;
    w.face.Returns(120, rng() % 8 ? P(&w.owner) : 0u);
}

void MakeString(cRZString *at, const char *text)
{
    at->mVTable = cRZString::VTable();
    ::new (&at->mString) std::string(text);
    at->mRefCount = 0;
}

// The segment and name vectors: 0..5 segments on the grid (some the same, some reversed) with a name each, in blocks
// from operator new with room to spare or none.
// `namesMatch`: a name for each segment (PlaceFootprint reads segment i's name unchecked; BuildSegments keeps the
// two vectors the same length).
void PlantSegments(std::mt19937 &rng, bool namesMatch)
{
    Object &o = gw.object;
    const unsigned count = rng() % kMaxSegments;
    const unsigned capacity = count + (rng() % 2 ? 0 : 1 + rng() % 3);
    auto *const segments = static_cast<float *>(::operator new(capacity * kSegmentSize + 1));
    for (unsigned i = 0; i < count; ++i) {
        float *const r = segments + i * 6;
        if (i > 0 && rng() % 4 == 0) {
            const float *const before = segments + (rng() % i) * 6;
            const bool reversed = rng() % 2;
            std::memcpy(r, before + (reversed ? 3 : 0), 12);
            std::memcpy(r + 3, before + (reversed ? 0 : 3), 12);
        } else {
            GridRect(rng, r);
            if (rng() % 5 == 0) std::memcpy(r + 3, r, 12); // both ends one point
        }
    }
    At32<float *>(o, kSegments) = segments;
    At32<float *>(o, kSegments + 4) = segments + count * 6;
    At32<float *>(o, kSegments + 8) = segments + capacity * 6;
    const unsigned names = namesMatch || rng() % 8 ? count : rng() % kMaxSegments;
    const unsigned nameCapacity = names + rng() % 3;
    auto *const strings = static_cast<cRZString *>(::operator new(nameCapacity * sizeof(cRZString) + 1));
    for (unsigned i = 0; i < names; ++i) {
        char text[24];
        std::snprintf(text, sizeof text, i % 3 ? "wall_%u" : "a_long_cutout_name_%u", i);
        MakeString(strings + i, text);
    }
    At32<cRZString *>(o, kStrings) = strings;
    At32<cRZString *>(o, kStrings + 4) = strings + names;
    At32<cRZString *>(o, kStrings + 8) = strings + nameCapacity;
}

// The object after the call: its words (the vectors' as counts from their first element; capacities left out), the
// segments' words, the names' texts. Then the vectors are freed.
void NoteObject()
{
    Object &o = gw.object;
    auto *const segments = At32<uint8_t *>(o, kSegments);
    auto *const strings = At32<uint8_t *>(o, kStrings);
    drawfx::Call c;
    c.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4) {
        uint32_t word = At32<uint32_t>(o, at);
        if (at == kVbptr) word = 0;
        else if (at == kSegments || at == kStrings || at == kSegments + 8 || at == kStrings + 8) word = 0;
        else if (at == kSegments + 4) word = uint32_t(At32<uint8_t *>(o, at) - segments) / kSegmentSize;
        else if (at == kStrings + 4) word = uint32_t(At32<uint8_t *>(o, at) - strings) / sizeof(cRZString);
        c.words.push_back(word);
    }
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call s;
    s.note = "segments";
    for (uint8_t *p = segments; p != At32<uint8_t *>(o, kSegments + 4); p += 4)
        s.words.push_back(*reinterpret_cast<uint32_t *>(p));
    drawfx::gLog.push_back(std::move(s));
    drawfx::Call n;
    n.note = "names";
    for (uint8_t *p = strings; p != At32<uint8_t *>(o, kStrings + 4); p += sizeof(cRZString)) {
        cRZString *const str = reinterpret_cast<cRZString *>(p);
        n.words.push_back(str->mRefCount);
        n.text += str->mString + '\x1f';
        str->mString.~basic_string();
    }
    drawfx::gLog.push_back(std::move(n));
    ::operator delete(segments);
    ::operator delete(strings);
}

void NoteRefs()
{
    World &w = gw;
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.tracker.refs), uint32_t(w.hosts[0].refs),
                          uint32_t(w.hosts[1].refs), uint32_t(w.hosts[2].refs), uint32_t(w.mains[0].refs),
                          uint32_t(w.attributes.refs), uint32_t(w.treeOwner.refs)});
}

using TCutout = void(__fastcall *)(void *, void *, char *, float *, uint32_t);
using TRemoveFence = void(__fastcall *)(void *, void *, float *, uint32_t);
using TRect = void(__fastcall *)(void *, void *, float *);
using TBuild = void(__fastcall *)(void *, void *);
using TPlace = void(__fastcall *)(void *, void *, const float *, const int32_t *, uint32_t, uint32_t);
using TUnplace = void(__fastcall *)(void *, void *, const float *, const int32_t *, uint32_t);

difftest::Context *gCtx;
template <class Fn, class G> Fn Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<Fn>(rva) : reinterpret_cast<Fn>(ours);
}

void SeedRect(std::mt19937 &rng, float *r)
{
    GridRect(rng, r);
    if (rng() % 3 == 0)
        for (int k = 0; k < 6; ++k) r[k] = k % 3 == 2 ? std::bit_cast<float>(LevelBits(rng)) : Finite(rng);
}

void RunCutout(bool original, std::mt19937 &rng)
{
    FillObject(rng);
    PlantWorld(rng, true);
    float rect[6];
    SeedRect(rng, rect);
    char name[] = "cutout_name";
    char *const text = rng() % 4 ? name : nullptr;
    Body<TCutout>(original, 0x266b50, &F::SetWallCutout)(gw.object.bytes, nullptr, text, rect, Word(rng));
}

void RunRemoveFence(bool original, std::mt19937 &rng)
{
    FillObject(rng);
    PlantWorld(rng, true);
    float rect[6];
    SeedRect(rng, rect);
    Body<TRemoveFence>(original, 0x25d4c0, &F::RemoveFenceSegment)(gw.object.bytes, nullptr, rect, Word(rng));
}

void RunRect(bool original, std::mt19937 &rng, uint32_t rva, TRect ours, bool point)
{
    FillObject(rng);
    PlantWorld(rng, false);
    float rect[6];
    SeedRect(rng, rect);
    if (point && rng() % 2) std::memcpy(rect + 3, rect, 12);
    if (rng() % 6 == 0) *GameAddress<uint32_t>(kWorldDbCell) = 0; // no world DB (Build sets the cell again)
    Body<TRect>(original, rva, ours)(gw.object.bytes, nullptr, rect);
    uint32_t words[6];
    std::memcpy(words, rect, sizeof words);
    drawfx::Note("rect", {words[0], words[1], words[2], words[3], words[4], words[5]});
}

// Shared by BuildSegments, PlaceFootprint and UnplaceFootprint: the object with its vectors, the owner's multi-tile
// face (or none), the name text.
void PlantFootprint(std::mt19937 &rng, bool namesMatch)
{
    FillObject(rng);
    PlantSegments(rng, namesMatch);
    gw.placed = ByteWord(rng, rng() % 5 ? AnyBool(rng) | 1u : 0u);
    gw.nameText = kNames[rng() % std::size(kNames)];
    if (rng() % 6) PlantMultiTile(rng);
}

void RunBuild(bool original, std::mt19937 &rng)
{
    PlantFootprint(rng, false);
    PlantWorld(rng, true);
    Body<TBuild>(original, 0x25abc0, &F::BuildSegments)(gw.object.bytes, nullptr);
    NoteObject();
}

void SeedPlacement(std::mt19937 &rng, float *position, int32_t &facing)
{
    static const uint32_t kFacings[] = {0, 2, 4, 6, 0, 2, 4, 6, 1, 3, 7, 8, 0xffffffffu};
    facing = int32_t(Pick(rng, kFacings, std::size(kFacings)));
    position[0] = rng() % 3 ? float(int(rng() % 5)) * 10.0f : Finite(rng);
    position[1] = rng() % 3 ? float(int(rng() % 5)) * 10.0f : Finite(rng);
    position[2] = std::bit_cast<float>(LevelBits(rng));
}

void RunPlace(bool original, std::mt19937 &rng)
{
    PlantFootprint(rng, true);
    PlantWorld(rng, true);
    // mSegmentsBuilt: the segments built (mostly), or not yet.
    gw.object.bytes[kM80] = uint8_t(rng() % 4 ? AnyBool(rng) | 1u : 0u);
    float position[3];
    int32_t facing;
    SeedPlacement(rng, position, facing);
    Body<TPlace>(original, 0x258300, &F::PlaceFootprint)(gw.object.bytes, nullptr, position, &facing, Word(rng),
                                                         Word(rng));
    NoteObject();
}

void RunUnplace(bool original, std::mt19937 &rng)
{
    PlantFootprint(rng, false);
    PlantWorld(rng, true);
    float position[3];
    int32_t facing;
    SeedPlacement(rng, position, facing);
    Body<TUnplace>(original, 0x264350, &F::UnplaceFootprint)(gw.object.bytes, nullptr, position, &facing, Word(rng));
    NoteObject();
}

constexpr unsigned kCases = 8;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    switch (which) {
    case 0: RunCutout(original, rng); break;
    case 1: RunRemoveFence(original, rng); break;
    case 2: RunRect(original, rng, 0x266ed0, &F::RestoreFenceSegment, false); break;
    case 3: RunRect(original, rng, 0x25d530, &F::RemovePost, true); break;
    case 4: RunRect(original, rng, 0x266fa0, &F::RestorePost, true); break;
    case 5: RunBuild(original, rng); break;
    case 6: RunPlace(original, rng); break;
    case 7: RunUnplace(original, rng); break;
    }
    NoteRefs();
}

} // namespace

// Verifies (lane 261126s): cObject::PlaceFootprint 0x258300, UnplaceFootprint 0x264350, BuildSegments 0x25abc0,
// SetWallCutout 0x266b50, RemoveFenceSegment 0x25d4c0, RestoreFenceSegment 0x266ed0, RemovePost 0x25d530, RestorePost
// 0x266fa0, ConnectPoints 0x269d90 (through its callers).
DIFF_TEST(SG_ObjectFootprint, 0x258300)
{
    gCtx = &ctx;
    // The bodies are the image's cObject primary vtable's (0xdb0424) slots 9 and 10.
    void *const *const primary = GameAddress<void *const>(0xdb0424);
    if (primary[9] != GameAddress<void>(0x258300) || primary[10] != GameAddress<void>(0x264350))
        ctx.Fail("the original's primary vtable does not hold the slots this test names");
    using Construct5 = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t);
    shape::StandIn placed{0x7e3520u, &worldobjects::IsPlaced, &StandPlaced};
    shape::StandIn kind13{0x7ef760u, &worldcatalog::IsKind1Or3, &StandKind1Or3};
    shape::StandIn kind3{0x7ef7b0u, &worldcatalog::IsKind3, &StandKind3};
    shape::StandIn construct{0x1d0df0u, static_cast<Construct5>(&cTSString::Construct), &StandConstruct};
    shape::StandIn format{0x26b190u, &F::FormatSegmentName, &StandFormat};
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{GameAddress<void>(0x82540f), shape::CodeOf(&GameDelete)};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject footprint", kCases * 500,
                     [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
