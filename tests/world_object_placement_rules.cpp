// Differential tests for the site and neighbour rules of object placement (lane 261214s,
// src/world/ObjectPlacementRules.cpp) and the object-report constructor 0x7f0220 (src/world/SnapState.cpp): the original at
// its RVA against ours, on one shared fixture.
//
// Fixture: worldfx fakes for everything the rules call through a vtable (the world DB in its cache cell, its partitions,
// curved pools and outside support; two objects with their infos and attribute tables; the allocator service whose Free
// the footprint buffers go back through), all answering from one random Config per trial. Yes/no answers come from
// per-query bit masks taken call by call, so every combination of a function's tests is reached across trials.
// Every call is logged as an event with its arguments followed through the pointers (positions and tiles as words;
// bool and byte arguments as their low byte, the only part the callee reads).
// Stood in on both sides (shape::StandIn) and logged the same way: every query helper the rules call (the tile, deck,
// ceiling, roof, road-zone, awning and catalog queries), the ground height of the report constructors (0x7dddc0) and
// SnapState::Add (0x7f0720: logs the report's six words). Also stood in on both sides (ours since lane 261214za):
// CollectFootprintRects 0x7e95b0 (rectangles and extent from the configuration, in malloc'd blocks the fake service's
// Free logs and frees) and FootprintsOverlap 0x7e78a0. Run for real on each side: the report constructors 0x7eff40 /
// 0x7effb0, PositionToTile / PositionToTileQuadrant, the rectangle helpers of CollectTileEdgeSegments,
// IsPlacementType76 under ValidateGroundAndSite, and the std::set inserts (the image's operator new 0x824632; ours).
//
// Compared: the result, the bytes the call writes that the caller reads (the set's segments, the report), and the
// event log in order.
//
// Narrowing (docs/verification.md, "Narrowing tests"):
// - Positions are quarter-tile values on small tiles; levels -1..3 (the level word as integer bits).
// - Tiles handed to stood-in queries are logged by x, y and level only (and a quadrant's quadrant byte): the rest of
//   WorldTile / TileQuadrant is padding or fields the queries do not read.
#include "code_patch.h"
#include "difftest.h"
#include "worldfx.h"

#include "ifaces/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "world/ObjectPlacementChecks.h"
#include "world/ObjectPlacementRules.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using ObjectPlacement::TileEdgeSegmentSet;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worldfx::Fake;

namespace placement_rules_test {

// ---- the event log ----
std::vector<std::string> gEvents;

void Event(const char *fmt, ...)
{
    char buf[200];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    gEvents.emplace_back(buf);
}

uint32_t Bits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

float FromBits(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

std::string Words(const void *at, int count)
{
    std::string out;
    char buf[16];
    for (int i = 0; i < count; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t *>(at) + 4 * i, 4);
        std::snprintf(buf, sizeof(buf), "%08x ", word);
        out += buf;
    }
    return out;
}

std::string FirstDifference(const std::vector<std::string> &a, const std::vector<std::string> &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "at event %zu: ", i);
    return buf + (i < a.size() ? a[i] : std::string("(end)")) + " vs " + (i < b.size() ? b[i] : std::string("(end)"));
}

struct Rng {
    uint32_t state;
    uint32_t Next()
    {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    uint32_t Below(uint32_t n) { return Next() % n; }
    bool Chance(uint32_t percent) { return Below(100) < percent; }
    float Quarter(int lo, uint32_t span) { return float(lo) + float(Below(span)) * 0.25f; }
    // A yes/no mask: all yes, all no, or mixed call by call.
    uint32_t Mask()
    {
        const uint32_t pick = Below(4);
        if (pick == 0) return 0xffffffffu;
        if (pick == 1) return 0;
        return Next() ^ (Next() << 16);
    }
};

template <class T> uint32_t Word(T *p)
{
    return uint32_t(reinterpret_cast<uintptr_t>(p));
}
template <class T> T *Arg(uint32_t word)
{
    return reinterpret_cast<T *>(uintptr_t(word));
}

// ---- the configuration every fake answers from ----
struct Rect {
    float x1, y1, x2, y2;
};

// The yes/no queries, each answering from its own mask call by call.
enum Query {
    kInWorld, kInside, kSupported, kWholeDeck, kSunken, kKind4, kBesideRaised, kAllCorners, kRoad, kFlat, kDeckInPool,
    kAnyCorner, kClearOfRoofs, kCeilingHigh, kCeilingLow, kAwning, kKind1Or3, kKind2, kHasFloor, kHasAnyFloor,
    kFloorOrGround, kHasPost, kPoolFind, kObjectAt, kOverlap, kCollect, kQueryCount
};

// The attributes the rules read, in this order (others answer 0).
constexpr uint32_t kAttributes[] = {0x1e, 0x2a, 0x3b, 0x3f, 0x52, 0xd};
constexpr int kAttributeCount = 6;

struct ObjectConfig {
    uint16_t attribute[kAttributeCount];
    uint32_t stateFlags;
    int32_t kind;
    bool kind8Or9, kind8Or9B, slot107, notifies;
    uint16_t placementFlags;
    int32_t tileCount;
    float tileRects[4][6];
    int rectCount; // slot 65's footprint
    Rect rects[4];
    Rect extent;
    float key[3];    // slot 42's position (level as bits)
    float height;    // slot 44
    float placed[3]; // slot 40
    bool hasInfo;
    uint32_t dataId;
    uint32_t tableFlags; // the attribute table's entry 0x4b
};

struct LayerConfig {
    bool ok;
    int count;
    Rect rects[4];
    Rect extent;
};

struct Config {
    ObjectConfig object[2];
    uint32_t mask[kQueryCount];
    int32_t minLevel, maxLevel;
    int16_t room[2];
    uint32_t postIds[4];
    bool hasOutside;
    int32_t snow[4];
    uint32_t objectAt; // ObjectAtVertex's answer when there is an object: id 0 or 7
    LayerConfig layers[2]; // CollectFootprintRects by layer: 0 and 2
};

Config gCfg;
int gCount[kQueryCount];
int gPostCount, gSnowCount;

bool Ask(Query q)
{
    return (gCfg.mask[q] >> (gCount[q]++ & 31)) & 1;
}

// ---- the fakes ----
Fake &gWorld = worldfx::gWorldDb;
Fake gPartitions, gPools, gOutside, gService, gObject[2], gInfo[2], gTable[2];
FootprintCache gFootprint[2];
Rect gRectStore[2][4];
void *gBlocks[2]; // the blocks the image's CollectFootprintRects stand-in hands out, by layer
alignas(8) uint8_t gState[0x40]; // the SnapState the rules are given (only its address is used: Add is stood in)

int IndexOf(Fake *object)
{
    return object == &gObject[1] ? 1 : 0;
}
const char *ObjectName(const void *object)
{
    return object == &gObject[0] ? "subject" : object == &gObject[1] ? "other" : object ? "?" : "null";
}
ObjectConfig &ConfigOf(Fake *object)
{
    return gCfg.object[IndexOf(object)];
}
ifaces::cTSObject *Subject()
{
    return reinterpret_cast<ifaces::cTSObject *>(&gObject[0]);
}
ifaces::cTSObject *Other()
{
    return reinterpret_cast<ifaces::cTSObject *>(&gObject[1]);
}
SnapState *State()
{
    return reinterpret_cast<SnapState *>(gState);
}

// the world DB
uint32_t WorldPartitions(Fake *, const uint32_t *)
{
    Event("world partitions");
    return Word(&gPartitions);
}
uint32_t WorldPools(Fake *, const uint32_t *)
{
    Event("world curved pools");
    return Word(&gPools);
}
uint32_t WorldOutside(Fake *, const uint32_t *)
{
    Event("world outside support");
    return gCfg.hasOutside ? Word(&gOutside) : 0;
}
uint32_t WorldInWorld(Fake *, const uint32_t *a)
{
    Event("in world %08x %08x", a[0], a[1]);
    return Ask(kInWorld);
}
uint32_t WorldInside(Fake *, const uint32_t *a)
{
    Event("inside %s", Words(Arg<void>(a[0]), 3).c_str());
    return Ask(kInside);
}
uint32_t WorldMinLevel(Fake *, const uint32_t *)
{
    Event("min level");
    return uint32_t(gCfg.minLevel);
}
uint32_t WorldMaxLevel(Fake *, const uint32_t *)
{
    Event("max level");
    return uint32_t(gCfg.maxLevel);
}
template <Query Q> uint32_t WorldFloor(Fake *, const uint32_t *a)
{
    Event("floor query %d %s%02x %02x", int(Q), Words(Arg<void>(a[0]), 3).c_str(), a[1] & 0xff, a[2] & 0xff);
    return Ask(Q);
}
uint32_t WorldObjectAt(Fake *, const uint32_t *a)
{
    Event("object at %s", Words(Arg<void>(a[0]), 3).c_str());
    return Ask(kObjectAt) ? gCfg.objectAt : 0xffffffffu;
}

// the partitions
uint32_t PartitionsHasPost(Fake *, const uint32_t *a)
{
    Event("has post %s", Words(Arg<void>(a[0]), 3).c_str());
    return Ask(kHasPost);
}
uint32_t PartitionsPostId(Fake *, const uint32_t *a)
{
    Event("post id %s", Words(Arg<void>(a[0]), 3).c_str());
    return gCfg.postIds[gPostCount++ & 3];
}
uint32_t PartitionsRoom(Fake *, const uint32_t *a)
{
    Event("room at %s%d %02x", Words(Arg<void>(a[0]), 3).c_str(), int32_t(a[1]), a[2] & 0xff);
    return uint32_t(uint16_t(gCfg.room[a[1] & 1]));
}

// the curved pools and outside support
uint32_t PoolsFind(Fake *, const uint32_t *a)
{
    Event("pool find %08x %08x %s", a[0], a[1], a[2] ? "out" : "null");
    return Ask(kPoolFind);
}
uint32_t OutsideSnow(Fake *, const uint32_t *a)
{
    Event("snow at %s", Words(Arg<void>(a[0]), 3).c_str());
    return uint32_t(gCfg.snow[gSnowCount++ & 3]);
}

// the allocator service: only Free is reached (the footprint buffers' release)
uint32_t ServiceFree(Fake *, const uint32_t *a)
{
    void *const block = Arg<void>(a[0]);
    Event("free %s", block == gBlocks[0] ? "layer 0" : block == gBlocks[1] ? "layer 2" : block ? "other" : "null");
    for (void *&b : gBlocks)
        if (b == block) b = nullptr;
    std::free(block);
    return 0;
}

// the objects
uint32_t ObjectAddRef(Fake *self, const uint32_t *)
{
    Event("%s add ref", ObjectName(self));
    return 2;
}
uint32_t ObjectRelease(Fake *self, const uint32_t *)
{
    Event("%s release", ObjectName(self));
    return 1;
}
uint32_t ObjectAttribute(Fake *self, const uint32_t *a)
{
    Event("%s attribute %#x", ObjectName(self), a[0]);
    for (int i = 0; i < kAttributeCount; ++i)
        if (kAttributes[i] == a[0]) return ConfigOf(self).attribute[i];
    return 0;
}
uint32_t ObjectStateFlags(Fake *self, const uint32_t *)
{
    Event("%s state flags", ObjectName(self));
    return ConfigOf(self).stateFlags;
}
uint32_t ObjectPlaced(Fake *self, const uint32_t *a)
{
    Event("%s placed position", ObjectName(self));
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).placed, 12);
    return a[0];
}
uint32_t ObjectKey(Fake *self, const uint32_t *a)
{
    Event("%s definition key", ObjectName(self));
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).key, 12);
    return a[0];
}
float ObjectHeight(Fake *self, const uint32_t *)
{
    Event("%s standing height", ObjectName(self));
    return ConfigOf(self).height;
}
uint32_t ObjectInfo(Fake *self, const uint32_t *)
{
    Event("%s info", ObjectName(self));
    return ConfigOf(self).hasInfo ? Word(&gInfo[IndexOf(self)]) : 0;
}
uint32_t InfoDataId(Fake *self, const uint32_t *)
{
    const int index = self == &gInfo[1] ? 1 : 0;
    Event("info %d data id", index);
    return gCfg.object[index].dataId;
}
uint32_t ObjectTable(Fake *self, const uint32_t *)
{
    Event("%s attribute table", ObjectName(self));
    return Word(&gTable[IndexOf(self)]);
}
uint32_t TableFlags(Fake *self, const uint32_t *a)
{
    const int index = self == &gTable[1] ? 1 : 0;
    Event("table %d flags %#x", index, a[0]);
    return gCfg.object[index].tableFlags;
}
uint32_t ObjectFootprint(Fake *self, const uint32_t *a)
{
    const int index = IndexOf(self);
    Event("%s footprint %s%d", ObjectName(self), Words(Arg<void>(a[0]), 3).c_str(), *Arg<int32_t>(a[1]));
    const ObjectConfig &c = gCfg.object[index];
    for (int i = 0; i < c.rectCount; ++i) gRectStore[index][i] = c.rects[i];
    FootprintCache &cache = gFootprint[index];
    cache.mBegin = &gRectStore[index][0].x1;
    cache.mEnd = &gRectStore[index][c.rectCount].x1;
    cache.mCapacity = cache.mEnd;
    cache.mMinX = c.extent.x1;
    cache.mMinY = c.extent.y1;
    cache.mMaxX = c.extent.x2;
    cache.mMaxY = c.extent.y2;
    return Word(&cache);
}
uint32_t ObjectKind(Fake *self, const uint32_t *)
{
    Event("%s kind", ObjectName(self));
    return uint32_t(ConfigOf(self).kind);
}
uint32_t ObjectKind8Or9(Fake *self, const uint32_t *)
{
    Event("%s kind 8 or 9", ObjectName(self));
    return ConfigOf(self).kind8Or9;
}
uint32_t ObjectKind8Or9B(Fake *self, const uint32_t *)
{
    Event("%s kind 8 or 9 (b)", ObjectName(self));
    return ConfigOf(self).kind8Or9B;
}
uint32_t ObjectSlot107(Fake *self, const uint32_t *)
{
    Event("%s slot 107", ObjectName(self));
    return ConfigOf(self).slot107;
}
uint32_t ObjectNotifies(Fake *self, const uint32_t *)
{
    Event("%s notifies on unplace", ObjectName(self));
    return ConfigOf(self).notifies;
}
uint32_t ObjectPlacementFlags(Fake *self, const uint32_t *)
{
    Event("%s placement flags", ObjectName(self));
    return ConfigOf(self).placementFlags;
}
uint32_t ObjectTileCount(Fake *self, const uint32_t *)
{
    Event("%s tile count", ObjectName(self));
    return uint32_t(ConfigOf(self).tileCount);
}
uint32_t ObjectTileRect(Fake *self, const uint32_t *a)
{
    const int32_t index = int32_t(a[1]);
    Event("%s tile rect %d", ObjectName(self), index);
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).tileRects[index & 3], 24);
    return 0;
}

void SetUpFakes()
{
    gWorld.Reset(1);
    gWorld.Set(38, 0, 0, &WorldPools);
    gWorld.Set(39, 0, 0, &WorldPartitions);
    gWorld.Set(50, 3, 0, &WorldFloor<kHasFloor>);
    gWorld.Set(51, 3, 0, &WorldFloor<kHasAnyFloor>);
    gWorld.Set(52, 3, 0, &WorldFloor<kFloorOrGround>);
    gWorld.Set(68, 1, 0, &WorldObjectAt);
    gWorld.Set(71, 1, 0, &WorldInside);
    gWorld.Set(72, 2, 0, &WorldInWorld);
    gWorld.Set(88, 0, 0, &WorldMinLevel);
    gWorld.Set(89, 0, 0, &WorldMaxLevel);
    gWorld.Set(100, 0, 0, &WorldOutside);
    gPartitions.Reset(2);
    gPartitions.Set(59, 1, 0, &PartitionsHasPost);
    gPartitions.Set(65, 1, 0, &PartitionsPostId);
    gPartitions.Set(80, 3, 0, &PartitionsRoom);
    gPools.Reset(3);
    gPools.Set(14, 3, 0, &PoolsFind);
    gOutside.Reset(4);
    gOutside.Set(15, 1, 0, &OutsideSnow);
    gService.Reset(5);
    gService.Set(4, 1, 0, &ServiceFree);
    for (int i = 0; i < 2; ++i) {
        Fake &o = gObject[i];
        o.Reset(10 + i);
        o.Set(1, 0, 0, &ObjectAddRef);
        o.Set(2, 0, 0, &ObjectRelease);
        o.Set(13, 1, 0, &ObjectAttribute);
        o.Set(28, 0, 0, &ObjectStateFlags);
        o.Set(40, 1, 0, &ObjectPlaced);
        o.Set(42, 1, 0, &ObjectKey);
        o.SetFloatFn(44, 0, &ObjectHeight);
        o.Set(61, 0, 0, &ObjectInfo);
        o.Set(64, 0, 0, &ObjectTable);
        o.Set(65, 2, 0, &ObjectFootprint);
        o.Set(98, 0, 0, &ObjectKind);
        o.Set(99, 0, 0, &ObjectKind8Or9);
        o.Set(107, 0, 0, &ObjectSlot107);
        o.Set(138, 0, 0, &ObjectNotifies);
        o.Set(153, 0, 0, &ObjectPlacementFlags);
        o.Set(161, 0, 0, &ObjectTileCount);
        o.Set(169, 2, 0, &ObjectTileRect);
        o.Set(191, 0, 0, &ObjectKind8Or9B);
        gInfo[i].Reset(20 + i);
        gInfo[i].Set(28, 0, 0, &InfoDataId);
        gTable[i].Reset(30 + i);
        gTable[i].Set(3, 1, 0, &TableFlags);
    }
}

// ---- stand-ins: the query helpers (both sides) ----
std::string TileWords(const void *tile)
{
    return Words(tile, 3);
}
std::string QuadrantWords(const worldmath::TileQuadrant *q)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "q%02x", unsigned(q->quadrant));
    return Words(q, 3) + buf;
}

bool __cdecl StandSupported(const worldmath::TileQuadrant *tile, bool a, bool b, bool c, bool d, bool e)
{
    Event("supported %s %d%d%d%d%d", QuadrantWords(tile).c_str(), a, b, c, d, e);
    return Ask(kSupported);
}
bool __cdecl StandWholeDeck(const int32_t *tile)
{
    Event("whole deck %s", TileWords(tile).c_str());
    return Ask(kWholeDeck);
}
bool __cdecl StandSunken(const int32_t *tile)
{
    Event("sunken %s", TileWords(tile).c_str());
    return Ask(kSunken);
}
bool __cdecl StandKind4(const worldmath::TileQuadrant *tile)
{
    Event("deck kind 4 %s", QuadrantWords(tile).c_str());
    return Ask(kKind4);
}
bool __cdecl StandBesideRaised(const WorldTile *tile)
{
    Event("beside raised %s", TileWords(tile).c_str());
    return Ask(kBesideRaised);
}
bool __cdecl StandAllCorners(const int32_t *tile)
{
    Event("all corners above %s", TileWords(tile).c_str());
    return Ask(kAllCorners);
}
bool __cdecl StandRoad(const WorldPoint *point, uint32_t flags)
{
    Event("road zone %s%u", Words(point, 3).c_str(), flags);
    return Ask(kRoad);
}
bool __cdecl StandFlat(const WorldTile *tile)
{
    Event("flat %s", TileWords(tile).c_str());
    return Ask(kFlat);
}
bool __cdecl StandDeckInPool(const WorldPoint *point)
{
    Event("deck in pool %s", Words(point, 3).c_str());
    return Ask(kDeckInPool);
}
bool __cdecl StandAnyCorner(const WorldTile *tile)
{
    Event("any corner above %s", TileWords(tile).c_str());
    return Ask(kAnyCorner);
}
bool __cdecl StandClearOfRoofs(ifaces::cTSObject *object, const float *position, const int32_t *facing)
{
    Event("clear of roofs %s %s%d", ObjectName(object), Words(position, 3).c_str(), *facing);
    return Ask(kClearOfRoofs);
}
bool __cdecl StandCeilingHigh(ifaces::cTSObject *object, const float *position)
{
    Event("ceiling high %s %s", ObjectName(object), Words(position, 3).c_str());
    return Ask(kCeilingHigh);
}
bool __cdecl StandCeilingLow(ifaces::cTSObject *object, const float *position)
{
    Event("ceiling low %s %s", ObjectName(object), Words(position, 3).c_str());
    return Ask(kCeilingLow);
}
bool __cdecl StandAwning(ifaces::cTSObject *object, const float *position)
{
    Event("awning %s %s", ObjectName(object), Words(position, 3).c_str());
    return Ask(kAwning);
}
bool __cdecl StandKind1Or3(const uint32_t *id)
{
    Event("catalog kind 1 or 3 %u", *id);
    return Ask(kKind1Or3);
}
bool __cdecl StandKind2(const uint32_t *id)
{
    Event("catalog kind 2 %u", *id);
    return Ask(kKind2);
}
float *__cdecl StandGround(float *out, const float *in)
{
    Event("ground %s", Words(in, 3).c_str());
    const float answer[3] = {in[0], in[1], in[0] * 0.5f - in[1] + 0.25f};
    std::memcpy(out, answer, 12);
    return out;
}
void __fastcall StandAdd(void *state, void *, const void *report)
{
    Event("%s add %s", state == gState ? "state" : "?", Words(report, 6).c_str());
}

// ---- stand-ins: the image's callees ours calls there ----
bool __cdecl StandCollect(ifaces::cTSObject *object, const float *position, const int32_t *facing, int32_t layer,
                          uint32_t flag, FootprintCache *out)
{
    Event("collect %s %s%d layer %d flag %u", ObjectName(object), Words(position, 3).c_str(), *facing, layer, flag);
    const int index = layer == 2 ? 1 : 0;
    const LayerConfig &c = gCfg.layers[index];
    const bool ok = Ask(kCollect) && c.ok;
    // Filled whether or not it answers yes (the callers free what it filled either way).
    if (c.count) {
        float *const block = static_cast<float *>(std::malloc(size_t(c.count) * 16));
        std::memcpy(block, c.rects, size_t(c.count) * 16);
        gBlocks[index] = block;
        out->mBegin = block;
        out->mEnd = block + 4 * c.count;
        out->mCapacity = out->mEnd;
    }
    out->mMinX = c.extent.x1;
    out->mMinY = c.extent.y1;
    out->mMaxX = c.extent.x2;
    out->mMaxY = c.extent.y2;
    return ok;
}
bool __cdecl StandOverlap(ifaces::cTSObject *subject, ifaces::cTSObject *other, const int32_t *facing)
{
    Event("footprints overlap %s %s %d", ObjectName(subject), ObjectName(other), *facing);
    return Ask(kOverlap);
}

struct StandIns {
    shape::StandIn supported{0x7df300, &worldlot::IsTileSupported, &StandSupported};
    shape::StandIn wholeDeck{0x7e0400, &ObjectPlacement::IsWholeTileDeckFoundation, &StandWholeDeck};
    shape::StandIn sunken{0x7e0470, &worldheights::IsSunkenTile, &StandSunken};
    shape::StandIn kind4{0x7e0920, &worldheights::IsDeckFoundationKind4Tile, &StandKind4};
    shape::StandIn besideRaised{0x7e11c0, &ObjectPlacement::IsBesideRaisedTile, &StandBesideRaised};
    shape::StandIn allCorners{0x7e1330, &ObjectPlacement::AllCornersAboveGround, &StandAllCorners};
    shape::StandIn road{0x7e1420, &worldheights::IsPointInLotRoadZone, &StandRoad};
    shape::StandIn flat{0x7e18d0, &worldstructure::IsTileFlat, &StandFlat};
    shape::StandIn deckInPool{0x7e1da0, &ObjectPlacement::IsDeckFoundationInsideCurvedPool, &StandDeckInPool};
    shape::StandIn anyCorner{0x7e2400, &worldheights::AnyCornerAboveGround, &StandAnyCorner};
    shape::StandIn clearOfRoofs{0x7e69e0, &ObjectPlacement::ObjectClearOfRoofs, &StandClearOfRoofs};
    shape::StandIn ceilingHigh{0x7e8ef0, &ObjectPlacement::IsCeilingTooHighAt, &StandCeilingHigh};
    shape::StandIn ceilingLow{0x7e8f50, &ObjectPlacement::IsCeilingTooLowAt, &StandCeilingLow};
    shape::StandIn awning{0x7e9050, &ObjectPlacement::FootprintTouchesAwning, &StandAwning};
    shape::StandIn kind1Or3{0x7ef760, &worldcatalog::IsKind1Or3, &StandKind1Or3};
    shape::StandIn kind2{0x7ef790, &worldcatalog::IsKind2, &StandKind2};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn add{0x7f0720, shape::MemberCode(&SnapState::Add), &StandAdd};
    shape::StandIn collect{0x7e95b0u, &ObjectPlacement::CollectFootprintRects, &StandCollect};
    shape::StandIn overlap{0x7e78a0u, &ObjectPlacement::FootprintsOverlap, &StandOverlap};
};

// The cells the rules read: the world DB and the allocator service (with its guard marked done).
struct Cells {
    worldfx::Scope scope;
    Cells()
    {
        scope.Set(worldfx::kWorldDbCell, &gWorld);
        scope.Set(0x10c95d4, &gService);
        scope.SetWord(0x10c95d8, 0x80000000u);
    }
};

// ---- random configurations ----
Rect RandomRect(Rng &rng)
{
    Rect r;
    r.x1 = rng.Quarter(-1, 16);
    r.y1 = rng.Quarter(-1, 16);
    if (rng.Chance(12)) {
        r.x2 = r.x1 - rng.Quarter(0, 3); // empty in x (x2 <= x1)
        r.y2 = r.y1 + rng.Quarter(0, 8);
    } else if (rng.Chance(10)) {
        r.x2 = r.x1 + rng.Quarter(0, 8);
        r.y2 = r.y1; // empty in y
    } else {
        r.x2 = r.x1 + 0.25f + rng.Quarter(0, 10);
        r.y2 = r.y1 + 0.25f + rng.Quarter(0, 10);
    }
    return r;
}

Rect UnionOf(const Rect *rects, int count, Rng &rng)
{
    if (!count || rng.Chance(25)) return RandomRect(rng);
    Rect u = rects[0];
    for (int i = 1; i < count; ++i) {
        u.x1 = u.x1 < rects[i].x1 ? u.x1 : rects[i].x1;
        u.y1 = u.y1 < rects[i].y1 ? u.y1 : rects[i].y1;
        u.x2 = u.x2 > rects[i].x2 ? u.x2 : rects[i].x2;
        u.y2 = u.y2 > rects[i].y2 ? u.y2 : rects[i].y2;
    }
    return u;
}

Rect ExactUnion(const Rect *rects, int count)
{
    Rect u = rects[0];
    for (int i = 1; i < count; ++i) {
        u.x1 = u.x1 < rects[i].x1 ? u.x1 : rects[i].x1;
        u.y1 = u.y1 < rects[i].y1 ? u.y1 : rects[i].y1;
        u.x2 = u.x2 > rects[i].x2 ? u.x2 : rects[i].x2;
        u.y2 = u.y2 > rects[i].y2 ? u.y2 : rects[i].y2;
    }
    return u;
}

// FootprintsOverlapWithin: one of our ground rectangles starts (or ends) exactly where the other's ends plus the
// margin, computed in float, or one float step either side, with a non-dyadic margin. "a < b + m" and "a - m < b" round
// differently there, so the order of each comparison is tested, not only its sense.
void PlantMarginTie(Config &c, Rng &rng, float &margin)
{
    const float odd[] = {0.1f, 0.3f, 0.7f, 1.1f};
    margin = odd[rng.Below(4)];
    ObjectConfig &other = c.object[1];
    LayerConfig &ours = c.layers[0];
    if (!other.rectCount) other.rectCount = 1, other.rects[0] = Rect{1.0f, 1.0f, 3.0f, 3.0f};
    if (!ours.count) ours.count = 1, ours.rects[0] = Rect{0.0f, 0.0f, 1.0f, 1.0f};
    Rect &theirs = other.rects[rng.Below(uint32_t(other.rectCount))];
    Rect &mine = ours.rects[rng.Below(uint32_t(ours.count))];
    theirs.x1 = rng.Quarter(-1, 40) + float(rng.Below(5)) * 0.1f;
    theirs.y1 = rng.Quarter(-1, 40) + float(rng.Below(5)) * 0.1f;
    theirs.x2 = theirs.x1 + 0.25f + rng.Quarter(0, 8);
    theirs.y2 = theirs.y1 + 0.25f + rng.Quarter(0, 8);
    mine = theirs;
    const int step = int(rng.Below(3)) - 1;
    const float width = 0.25f + rng.Quarter(0, 8);
    switch (rng.Below(4)) {
    case 0: // ours starts past their right edge
        mine.x1 = std::nextafter(theirs.x2 + margin, step < 0 ? -1e9f : 1e9f);
        if (!step) mine.x1 = theirs.x2 + margin;
        mine.x2 = mine.x1 + width;
        break;
    case 1: // ours ends before their left edge
        mine.x2 = std::nextafter(theirs.x1 - margin, step < 0 ? -1e9f : 1e9f);
        if (!step) mine.x2 = theirs.x1 - margin;
        mine.x1 = mine.x2 - width;
        break;
    case 2:
        mine.y1 = std::nextafter(theirs.y2 + margin, step < 0 ? -1e9f : 1e9f);
        if (!step) mine.y1 = theirs.y2 + margin;
        mine.y2 = mine.y1 + width;
        break;
    default:
        mine.y2 = std::nextafter(theirs.y1 - margin, step < 0 ? -1e9f : 1e9f);
        if (!step) mine.y2 = theirs.y1 - margin;
        mine.y1 = mine.y2 - width;
        break;
    }
    other.extent = ExactUnion(other.rects, other.rectCount);
    ours.extent = ExactUnion(ours.rects, ours.count);
}

// FootprintTouchesCircle: a negative margin wider than a ground rectangle's half-width turns its edges inside out
// (left = x1 - margin past right = x2 + margin), and the circle's centre sits on one of them with the other axis
// outside, at a radius that reaches the corner only through the distance to one of the two edges.
void PlantInvertedEdge(Config &c, Rng &rng, float *centre, float &radius, float &margin)
{
    LayerConfig &ours = c.layers[0];
    ours.count = 1;
    Rect &r = ours.rects[0];
    margin = -0.25f;
    r.x1 = rng.Quarter(-1, 24);
    r.y1 = rng.Quarter(-1, 24);
    const bool narrowX = rng.Chance(50);
    r.x2 = r.x1 + (narrowX ? 0.25f : 1.0f + rng.Quarter(0, 8));
    r.y2 = r.y1 + (narrowX ? 1.0f + rng.Quarter(0, 8) : 0.25f);
    ours.extent = r;
    const float left = r.x1 - margin, right = r.x2 + margin, bottom = r.y1 - margin, top = r.y2 + margin;
    const float gap = rng.Chance(50) ? 0.25f : 0.5f;
    radius = gap * (rng.Chance(50) ? 1.2f : 1.5f);
    if (narrowX) {
        centre[0] = rng.Chance(50) ? left : right;
        centre[1] = rng.Chance(50) ? bottom - gap : top + gap;
    } else {
        centre[1] = rng.Chance(50) ? bottom : top;
        centre[0] = rng.Chance(50) ? left - gap : right + gap;
    }
}

int32_t RandomLevel(Rng &rng)
{
    return int32_t(rng.Below(5)) - 1;
}

uint16_t RandomBits(Rng &rng, const uint16_t *bits, int count, uint32_t percent)
{
    uint16_t out = 0;
    for (int i = 0; i < count; ++i)
        if (rng.Chance(percent)) out |= bits[i];
    if (rng.Chance(5)) out |= uint16_t(rng.Next());
    return out;
}

ObjectConfig RandomObject(Rng &rng)
{
    ObjectConfig c{};
    // 0x1e the room rule, 0x2a the site flags, 0x3b the placement type, 0x3f the stacking flags, 0x52 the surface flags,
    // 0xd the deck flag.
    const int16_t rooms[] = {0, 0, 1, 2, 3, -1};
    c.attribute[0] = uint16_t(rooms[rng.Below(6)]);
    const uint16_t site[] = {0x1, 0x2, 0x4, 0x100, 0x200, 0x800, 0x2000, 0x4000, 0x8000};
    c.attribute[1] = RandomBits(rng, site, 9, 35);
    const uint16_t types[] = {0x76, 0x4b, 0x4d, 0x75, 0x4c, 0x176};
    c.attribute[2] = rng.Chance(70) ? types[rng.Below(6)] : uint16_t(rng.Next());
    const uint16_t stacking[] = {0x1, 0x2, 0x4, 0x8};
    c.attribute[3] = RandomBits(rng, stacking, 4, 40);
    const uint16_t surface[] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x100};
    c.attribute[4] = RandomBits(rng, surface, 9, 25);
    c.attribute[5] = rng.Chance(60) ? 0 : uint16_t(1 + rng.Below(3));
    c.stateFlags = rng.Chance(40) ? 0x80000u : 0;
    if (rng.Chance(10)) c.stateFlags |= rng.Next();
    const int32_t kinds[] = {2, 8, 9, 10, 0, 5};
    c.kind = kinds[rng.Below(6)];
    c.kind8Or9 = rng.Chance(60);
    c.kind8Or9B = rng.Chance(50);
    c.slot107 = rng.Chance(40);
    c.notifies = rng.Chance(50);
    c.placementFlags = rng.Chance(60) ? 0x1000 : 0;
    if (rng.Chance(30)) c.placementFlags |= uint16_t(rng.Next());
    c.tileCount = int32_t(rng.Below(5));
    for (auto &rect : c.tileRects) {
        // A tile edge: two corners on whole or half tiles, the level word as integer bits.
        for (int i = 0; i < 6; ++i)
            rect[i] = i % 3 == 2 ? FromBits(uint32_t(rng.Below(3))) : float(int32_t(rng.Below(9)) - 4) * 0.5f;
    }
    c.rectCount = int(rng.Below(5));
    for (int i = 0; i < c.rectCount; ++i) c.rects[i] = RandomRect(rng);
    c.extent = UnionOf(c.rects, c.rectCount, rng);
    c.key[0] = rng.Quarter(-1, 24);
    c.key[1] = rng.Quarter(-1, 24);
    c.key[2] = FromBits(uint32_t(RandomLevel(rng)));
    c.height = rng.Chance(50) ? 0.0f : rng.Quarter(0, 8);
    for (int i = 0; i < 2; ++i) c.placed[i] = rng.Quarter(-2, 40);
    c.placed[2] = FromBits(uint32_t(RandomLevel(rng)));
    c.hasInfo = rng.Chance(85);
    c.dataId = rng.Below(3);
    c.tableFlags = rng.Chance(50) ? 0x93u : rng.Below(0x100);
    return c;
}

Config RandomConfig(Rng &rng)
{
    Config c{};
    c.object[0] = RandomObject(rng);
    c.object[1] = RandomObject(rng);
    for (uint32_t &m : c.mask) m = rng.Mask();
    c.minLevel = rng.Chance(80) ? 0 : int32_t(rng.Below(3)) - 1;
    c.maxLevel = rng.Chance(80) ? 3 : int32_t(rng.Below(4));
    c.room[0] = int16_t(rng.Chance(50) ? 0 : 1 + rng.Below(4));
    c.room[1] = int16_t(rng.Chance(50) ? 0 : 1 + rng.Below(4));
    for (uint32_t &id : c.postIds) id = rng.Below(8);
    c.hasOutside = rng.Chance(85);
    c.objectAt = rng.Chance(30) ? 0u : 7u;
    for (int32_t &s : c.snow) s = int32_t(rng.Below(4));
    for (LayerConfig &layer : c.layers) {
        layer.ok = rng.Chance(80);
        layer.count = int(rng.Below(4));
        for (int i = 0; i < layer.count; ++i) layer.rects[i] = RandomRect(rng);
        layer.extent = UnionOf(layer.rects, layer.count, rng);
    }
    return c;
}

int32_t RandomFacing(Rng &rng)
{
    return rng.Chance(90) ? int32_t(rng.Below(8)) : int32_t(rng.Below(20)) - 10;
}

WorldPoint RandomPoint(Rng &rng)
{
    return WorldPoint{rng.Quarter(-1, 24), rng.Quarter(-1, 24), RandomLevel(rng)};
}

// ---- the comparison ----
// Runs `call` once on each side with the same configuration; compares the result, `bytes` (the words the call writes
// that the caller reads, filled by `call`) and the events.
template <class Call> void CompareSides(difftest::Context &ctx, uint32_t trial, const Config &config, Call call)
{
    uint32_t results[2];
    std::string bytes[2];
    std::vector<std::string> events[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        SetUpFakes();
        gCfg = config;
        std::memset(gCount, 0, sizeof gCount);
        gPostCount = gSnowCount = 0;
        gEvents.clear();
        results[side] = call(side == 1, bytes[side]);
        events[side] = gEvents;
        for (void *&b : gBlocks) {
            if (b) ctx.Fail("trial %u: a footprint block was not freed", trial);
            std::free(b);
            b = nullptr;
        }
    }
    ++ctx.cases;
    if (results[0] != results[1]) ctx.Fail("trial %u: result %u vs %u", trial, results[0], results[1]);
    if (bytes[0] != bytes[1]) ctx.Fail("trial %u: out %s vs %s", trial, bytes[0].c_str(), bytes[1].c_str());
    if (events[0] != events[1])
        ctx.Fail("trial %u: events differ %s", trial, FirstDifference(events[0], events[1]).c_str());
}

// The set's segments in order, as words.
std::string SetWords(const TileEdgeSegmentSet &set)
{
    std::string out;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "n%zu: ", set.size());
    out += buf;
    for (const worldstructure::WallSegment &segment : set) out += Words(&segment, 6) + "| ";
    return out;
}

// A wall segment on whole tiles near the origin (so ends repeat across a set), now and then a hair off one.
worldstructure::WallSegment RandomSegment(Rng &rng)
{
    worldstructure::WallSegment s;
    s.from = {float(rng.Below(4)), float(rng.Below(4)), int32_t(rng.Below(2))};
    s.to = {float(rng.Below(4)), float(rng.Below(4)), int32_t(rng.Below(2))};
    if (rng.Chance(10)) s.to.x += 0.0005f;
    if (rng.Chance(10)) s.from.y -= 0.0005f;
    return s;
}

} // namespace placement_rules_test

using namespace placement_rules_test;

DIFF_TEST(WorldObjectPlacementRules_IsPlacementType76, 0x67c160)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *);
    const Fn original = ctx.Original<Fn>(0x67c160);
    for (uint32_t trial = 0; trial < 2000; ++trial) {
        Rng rng{trial * 2654435761u + 1u};
        const Config config = RandomConfig(rng);
        const bool none = rng.Chance(15);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            ifaces::cTSObject *const object = none ? nullptr : Subject();
            return uint32_t(isOurs ? ObjectPlacement::ObjectTraits::IsPlacementType76(object) : original(object));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_IsKind9DefinitionType93, 0x7e7180)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *);
    const Fn original = ctx.Original<Fn>(0x7e7180);
    for (uint32_t trial = 0; trial < 2000; ++trial) {
        Rng rng{trial * 40503u + 3u};
        const Config config = RandomConfig(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ObjectTraits::IsKind9DefinitionType93(Subject())
                                   : original(Subject()));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_SnapErrorReportAbout, 0x7f0220)
{
    using Fn = void *(__thiscall *)(void *, int32_t, ifaces::cTSObject *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x7f0220);
    for (uint32_t trial = 0; trial < 2000; ++trial) {
        Rng rng{trial * 7919u + 5u};
        const Config config = RandomConfig(rng);
        const int32_t code = int32_t(rng.Below(0x100));
        const uint32_t kind = rng.Below(4);
        const bool none = rng.Chance(25);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &bytes) {
            alignas(4) uint8_t memory[0x18];
            std::memset(memory, 0xab, sizeof memory);
            ifaces::cTSObject *const object = none ? nullptr : Subject();
            void *const result = isOurs ? ObjectPlacement::SnapErrorReportAdapters::ConstructAbout(memory, nullptr, code, object, kind)
                                        : original(memory, code, object, kind);
            bytes = Words(memory, 6);
            return uint32_t(result == memory);
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_ObjectConflictCode, 0x7eb8a0)
{
    using Fn = int32_t(__cdecl *)(ifaces::cTSObject *, ifaces::cTSObject *, const WorldPoint *, const int32_t *, float);
    const Fn original = ctx.Original<Fn>(0x7eb8a0);
    Cells cells;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 104729u + 7u};
        Config config = RandomConfig(rng);
        const WorldPoint point = RandomPoint(rng);
        // The other object at the point (exactly, within NearlyEqual's reach, just past it) or elsewhere.
        ObjectConfig &other = config.object[1];
        if (rng.Chance(70)) {
            other.key[0] = point.x;
            other.key[1] = point.y;
            other.key[2] = FromBits(uint32_t(rng.Chance(85) ? point.level : point.level + 1));
            const float nudges[] = {0.0f, 0.0f, 0.0005f, -0.0009f, 0.002f, -0.01f};
            other.key[rng.Below(2)] += nudges[rng.Below(6)];
        }
        const float height = rng.Chance(70) ? other.height : rng.Quarter(0, 8);
        if (rng.Chance(40)) config.object[1].dataId = config.object[0].dataId;
        const int32_t facing = RandomFacing(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ObjectConflictCode(Subject(), Other(), &point, &facing, height)
                                   : original(Subject(), Other(), &point, &facing, height));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_CollectTileEdgeSegments, 0x7e5e20)
{
    using Fn = void(__cdecl *)(ifaces::cTSObject *, const int32_t *, const float *, TileEdgeSegmentSet *);
    const Fn original = ctx.Original<Fn>(0x7e5e20);
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 31337u + 11u};
        const Config config = RandomConfig(rng);
        const int32_t facing = RandomFacing(rng);
        const float offset[3] = {float(int32_t(rng.Below(5)) - 2), float(int32_t(rng.Below(5)) - 2),
                                 FromBits(uint32_t(rng.Below(2)))};
        std::vector<worldstructure::WallSegment> start;
        for (uint32_t i = rng.Below(4); i; --i) start.push_back(RandomSegment(rng));
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &bytes) {
            TileEdgeSegmentSet set(start.begin(), start.end());
            if (isOurs) ObjectPlacement::CollectTileEdgeSegments(Subject(), &facing, offset, &set);
            else original(Subject(), &facing, offset, &set);
            bytes = SetWords(set);
            return 0u;
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_FootprintsOverlapWithin, 0x7e6630)
{
    using Fn = bool(__cdecl *)(const FootprintCache *, ifaces::cTSObject *, const float *, const int32_t *, float);
    const Fn original = ctx.Original<Fn>(0x7e6630);
    Cells cells;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 6151u + 13u};
        Config config = RandomConfig(rng);
        const WorldPoint point = RandomPoint(rng);
        const int32_t facing = RandomFacing(rng);
        const float margins[] = {0.0f, 0.25f, 0.5f, 1.0f, -0.25f, 0.1f, 0.3f, 0.7f};
        float margin = margins[rng.Below(8)];
        if (rng.Chance(35)) PlantMarginTie(config, rng, margin);
        // The other footprint: the other object's rectangles and extent.
        const ObjectConfig &o = config.object[1];
        Rect store[4];
        for (int i = 0; i < o.rectCount; ++i) store[i] = o.rects[i];
        const FootprintCache other = {&store[0].x1, &store[o.rectCount].x1, &store[o.rectCount].x1,
                                      o.extent.x1,  o.extent.y1,           o.extent.x2,
                                      o.extent.y2};
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::FootprintsOverlapWithin(&other, Subject(), &point.x, &facing, margin)
                                   : original(&other, Subject(), &point.x, &facing, margin));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_FootprintTouchesCircle, 0x7e5fd0)
{
    using Fn = bool(__cdecl *)(const float *, float, ifaces::cTSObject *, const float *, const int32_t *, float);
    const Fn original = ctx.Original<Fn>(0x7e5fd0);
    Cells cells;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 8000; ++trial) {
        Rng rng{trial * 92821u + 17u};
        Config config = RandomConfig(rng);
        const WorldPoint point = RandomPoint(rng);
        const int32_t facing = RandomFacing(rng);
        float centre[2] = {rng.Quarter(-3, 28), rng.Quarter(-3, 28)};
        const float radii[] = {0.0f, -0.5f, 0.25f, 0.5f, 1.0f, 1.25f, 2.5f};
        float radius = rng.Chance(80) ? radii[rng.Below(7)] : rng.Quarter(0, 16);
        const float margins[] = {0.0f, 0.25f, 0.5f, -0.25f};
        float margin = margins[rng.Below(4)];
        if (rng.Chance(30)) PlantInvertedEdge(config, rng, centre, radius, margin);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs
                                ? ObjectPlacement::FootprintTouchesCircle(centre, radius, Subject(), &point.x, &facing, margin)
                                : original(centre, radius, Subject(), &point.x, &facing, margin));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_ReportSharedSegmentEnds, 0x7e73f0)
{
    using Fn = bool(__cdecl *)(const TileEdgeSegmentSet *, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7e73f0);
    Cells cells;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 15485863u + 19u};
        const Config config = RandomConfig(rng);
        TileEdgeSegmentSet set;
        for (uint32_t i = rng.Below(6); i; --i) set.insert(RandomSegment(rng));
        SnapState *const state = rng.Chance(70) ? State() : nullptr;
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ReportSharedSegmentEnds(&set, state) : original(&set, state));
        });
    }
}

DIFF_TEST(WorldObjectPlacementRules_ValidateGroundAndSite, 0x7ebff0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const WorldPoint *, const int32_t *, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7ebff0);
    Cells cells;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 20000; ++trial) {
        Rng rng{trial * 2246822519u + 23u};
        Config config = RandomConfig(rng);
        // The footprint rectangles' corners on the extent's edges now and then, so truncation ties are met.
        ObjectConfig &subject = config.object[0];
        if (rng.Chance(20)) {
            subject.extent.x1 = float(int32_t(rng.Below(6)));
            subject.extent.y2 = float(int32_t(rng.Below(6))) - 0.75f;
        }
        const WorldPoint point = RandomPoint(rng);
        const int32_t facing = RandomFacing(rng);
        SnapState *const state = rng.Chance(70) ? State() : nullptr;
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ValidateGroundAndSite(Subject(), &point, &facing, state)
                                   : original(Subject(), &point, &facing, state));
        });
    }
}
