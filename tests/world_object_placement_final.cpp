// Differential tests for the last seven object placement validators (lane 261214za): CollectFootprintRects 0x7e95b0
// and FootprintsOverlap 0x7e78a0 (src/world/ObjectPlacementFootprints.cpp), ValidateAgainstNeighbour 0x7eced0 and
// ValidateNeighbours 0x7edf60 (src/world/ObjectPlacementNeighbours.cpp), ValidateSteps 0x7ebde0, ValidateSingle
// 0x7e8d10 and ValidateMultiTile 0x7e84b0 (src/world/ObjectPlacement.cpp): the original at its RVA against ours, on one
// shared fixture.
//
// Fixture: worldfx fakes for the objects (six, their person faces, tracker parts), the world DB in its cache cell, the
// allocator service (Allocate and Free with malloc / free, logged), and the director's COM with the kind-mask mapper;
// every answer comes from one random Config per trial. Slots 238 and 309 lie past worldfx's 192, so each object gets a
// wider vtable: worldfx's slots copied, those two added. Yes/no answers come from per-query bit masks taken call by call.
// Every call is logged as an event with its arguments followed through the pointers.
// Stood in on both sides (shape::StandIn) and logged the same way: every callee the seven functions make that is not a
// slot (each one's own callers stand in for it in turn), SnapState::Add / Reset and the ground height of the report
// constructors (0x7dddc0). Run for real on each side: the report constructors, the tile math, the rectangle rotation,
// the std::set inserts and walks, and the footprint vector's growth through the allocator service.
//
// Compared: the result, the bytes the call writes that the caller reads (the footprint cache, *valid), and the events.
//
// Narrowing (docs/verification.md, "Narrowing tests"):
// - Positions are quarter-tile values (plus a few off-grid fractions where the rounding is under test); levels -1..3 as
//   the level word's integer bits.
// - Tiles handed to the world DB and the stood-in queries are logged by x, y and level only (and a quadrant's quadrant
//   byte): the rest is padding or fields the callees do not read.
// - QueryInterface and GetClassObject answer 0 or 1 in eax with no junk above al.
#include "code_patch.h"
#include "difftest.h"
#include "worldfx.h"

#include "ifaces/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementRules.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using ObjectPlacement::SnapState;
using ObjectPlacement::TileEdgeSegmentSet;
using nTSWorld::WorldTile;
using worldfx::Fake;

namespace placement_final_test {

// ---- the event log ----
std::vector<std::string> gEvents;

void Event(const char *fmt, ...)
{
    char buf[240];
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

enum Query {
    kShares, kNotify, kConflict, kTouches, kWithin, kType93, kType76, kInside, kNeighbour, kGround, kWalls, kNeighbours,
    kDeck4, kKind8Object, kSteps, kSingle, kType5, kOnDeck, kShared, kQueryCount
};

constexpr int kObjects = 6;
constexpr int kParts = 5;

struct ObjectConfig {
    uint16_t attr62, attr28, attr4, attr3b;
    uint32_t attrJunk;
    int32_t kind;
    bool kind8Or9;
    bool isPerson;
    uint16_t personFlags[2];
    uint32_t body;
    bool pet19, pet50;
    uint8_t tile[3];
    float key[3];
    float placed[3];
    int32_t facing;
    uint16_t id;
    uint8_t flags14;
    bool s144, s145, lacks146, s100, s107, flags50;
    uint16_t rug;
    int rectCount; // slot 65
    Rect rects[4];
    Rect extent;
    float lead[3]; // slot 85
    bool spatialOk; // slot 182
    uint32_t spatialJunk;
    int spatialCount;
    Rect spatial[6];
    Rect spatialExtent;
    int32_t tileCount, cornerCount; // slots 161 / 159
    float tileSegs[4][6], cornerSegs[4][6];
    int edgeCount; // CollectTileEdgeSegments
    float edges[2][6];
};

struct Config {
    ObjectConfig object[kObjects];
    uint32_t mask[kQueryCount];
    int32_t conflictCode;
    uint32_t kindMask;
    uint8_t objectAt[16]; // TileObject's answers: an object index 1..5, or 0 for none
    uint8_t counts[8];    // CountObjects' answers
    int partCount;
    int trackerIndex;
    float partOffset[kParts][3];
};

Config gCfg;
int gCount[kQueryCount];
int gPersonCount[kObjects];

bool Ask(Query q)
{
    return (gCfg.mask[q] >> (gCount[q]++ & 31)) & 1;
}

// ---- the fakes ----
constexpr unsigned kWideSlots = 320;
Fake &gWorld = worldfx::gWorldDb;
Fake gService, gCom, gMapper, gObject[kObjects], gPerson[kObjects], gPart[kParts];
void *gWide[kObjects][kWideSlots];
FootprintCache gCache[kObjects];
Rect gRectStore[kObjects][4];
alignas(8) uint8_t gState[0x40]; // the SnapState handed over (only its address is used: Add and Reset are stood in)
uint32_t gSingleton[4];          // what the original's GetCachedSingletonC call finds cached (ours omits the call)
void *gDirectorTable[16];

int IndexOf(const void *object)
{
    for (int i = 0; i < kObjects; ++i)
        if (object == &gObject[i]) return i;
    return -1;
}
int PersonIndex(const void *person)
{
    for (int i = 0; i < kObjects; ++i)
        if (person == &gPerson[i]) return i;
    return -1;
}
int PartIndex(const void *part)
{
    for (int i = 0; i < kParts; ++i)
        if (part == &gPart[i]) return i;
    return -1;
}
std::string Name(const void *p)
{
    if (!p) return "null";
    char buf[16];
    if (IndexOf(p) >= 0) std::snprintf(buf, sizeof(buf), "o%d", IndexOf(p));
    else if (PersonIndex(p) >= 0) std::snprintf(buf, sizeof(buf), "p%d", PersonIndex(p));
    else if (PartIndex(p) >= 0) std::snprintf(buf, sizeof(buf), "part%d", PartIndex(p));
    else if (p == gState) std::snprintf(buf, sizeof(buf), "state");
    else std::snprintf(buf, sizeof(buf), "?");
    return buf;
}
std::string CacheName(const void *p)
{
    for (int i = 0; i < kObjects; ++i)
        if (p == &gCache[i]) return "cache" + std::to_string(i);
    return p ? "cache?" : "null";
}
ObjectConfig &ConfigOf(const void *object)
{
    const int i = IndexOf(object);
    return gCfg.object[i < 0 ? 0 : i];
}
ifaces::cTSObject *Object(int i)
{
    return reinterpret_cast<ifaces::cTSObject *>(&gObject[i]);
}
SnapState *State()
{
    return reinterpret_cast<SnapState *>(gState);
}

// the allocator service
uint32_t ServiceAllocate(Fake *, const uint32_t *a)
{
    Event("allocate %u", a[0]);
    return Word(std::malloc(a[0] ? a[0] : 1));
}
uint32_t ServiceFree(Fake *, const uint32_t *a)
{
    Event("free %s", a[0] ? "block" : "null");
    std::free(Arg<void>(a[0]));
    return 0;
}

// the director's COM and the kind-mask mapper
void *__fastcall DirectorCom(void *, void *)
{
    Event("director com");
    return &gCom;
}
uint32_t ComGetClassObject(Fake *, const uint32_t *a)
{
    Event("get class object %08x %08x", a[0], a[1]);
    *Arg<void *>(a[2]) = &gMapper;
    return 1;
}
uint32_t MapperMask(Fake *, const uint32_t *a)
{
    Event("mask for kind %u", a[0]);
    return gCfg.kindMask;
}
uint32_t MapperRelease(Fake *, const uint32_t *)
{
    Event("mapper release");
    return 0;
}

// the world DB
uint32_t WorldCount(Fake *, const uint32_t *a)
{
    const int32_t *tile = Arg<int32_t>(a[0]);
    Event("count objects %s", Words(tile, 3).c_str());
    return gCfg.counts[uint32_t(tile[0] * 3 + tile[1] * 5 + tile[2]) & 7];
}
uint32_t WorldInside(Fake *, const uint32_t *a)
{
    Event("inside %s", Words(Arg<void>(a[0]), 3).c_str());
    return Ask(kInside);
}

// the objects
uint32_t ObjectQi(Fake *self, const uint32_t *a)
{
    const int i = IndexOf(self);
    Event("%s qi %08x", Name(self).c_str(), a[0]);
    if (a[0] == 0x5a69d3d5u && gCfg.object[i].isPerson) {
        *Arg<void *>(a[1]) = &gPerson[i];
        return 1;
    }
    return 0;
}
uint32_t ObjectAddRef(Fake *self, const uint32_t *)
{
    Event("%s add ref", Name(self).c_str());
    return 2;
}
uint32_t ObjectRelease(Fake *self, const uint32_t *)
{
    Event("%s release", Name(self).c_str());
    return 1;
}
uint32_t ObjectAttribute(Fake *self, const uint32_t *a)
{
    Event("%s attribute %#x", Name(self).c_str(), a[0]);
    const ObjectConfig &c = ConfigOf(self);
    uint16_t value = 0;
    if (a[0] == 0x62) value = c.attr62;
    if (a[0] == 0x28) value = c.attr28;
    if (a[0] == 4) value = c.attr4;
    if (a[0] == 0x3b) value = c.attr3b;
    return value | c.attrJunk;
}
uint32_t ObjectPlaced(Fake *self, const uint32_t *a)
{
    Event("%s placed position", Name(self).c_str());
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).placed, 12);
    return a[0];
}
uint32_t ObjectKey(Fake *self, const uint32_t *a)
{
    Event("%s definition key", Name(self).c_str());
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).key, 12);
    return a[0];
}
uint32_t ObjectFacing(Fake *self, const uint32_t *)
{
    Event("%s facing", Name(self).c_str());
    return uint32_t(ConfigOf(self).facing);
}
uint32_t ObjectId(Fake *self, const uint32_t *)
{
    Event("%s id", Name(self).c_str());
    return ConfigOf(self).id;
}
uint32_t ObjectFootprint(Fake *self, const uint32_t *a)
{
    const int index = IndexOf(self);
    Event("%s footprint %s%d", Name(self).c_str(), Words(Arg<void>(a[0]), 3).c_str(), *Arg<int32_t>(a[1]));
    const ObjectConfig &c = gCfg.object[index];
    for (int i = 0; i < c.rectCount; ++i) gRectStore[index][i] = c.rects[i];
    FootprintCache &cache = gCache[index];
    cache.mBegin = &gRectStore[index][0].x1;
    cache.mEnd = &gRectStore[index][0].x1 + 4 * c.rectCount;
    cache.mCapacity = cache.mEnd;
    cache.mMinX = c.extent.x1;
    cache.mMinY = c.extent.y1;
    cache.mMaxX = c.extent.x2;
    cache.mMaxY = c.extent.y2;
    return Word(&cache);
}
uint32_t ObjectLead(Fake *self, const uint32_t *a)
{
    Event("%s lead tile offset", Name(self).c_str());
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).lead, 12);
    return 0;
}
uint32_t ObjectKind(Fake *self, const uint32_t *)
{
    Event("%s kind", Name(self).c_str());
    return uint32_t(ConfigOf(self).kind);
}
uint32_t ObjectKind8Or9(Fake *self, const uint32_t *)
{
    Event("%s kind 8 or 9", Name(self).c_str());
    return ConfigOf(self).kind8Or9;
}
uint32_t ObjectSlot100(Fake *self, const uint32_t *)
{
    Event("%s slot 100", Name(self).c_str());
    return ConfigOf(self).s100;
}
uint32_t ObjectTileBytes(Fake *self, const uint32_t *a)
{
    Event("%s tile bytes", Name(self).c_str());
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).tile, 3);
    return a[0];
}
uint32_t ObjectSlot107(Fake *self, const uint32_t *)
{
    Event("%s slot 107", Name(self).c_str());
    return ConfigOf(self).s107;
}
uint32_t ObjectRug(Fake *self, const uint32_t *)
{
    Event("%s rug material", Name(self).c_str());
    return ConfigOf(self).rug | ConfigOf(self).attrJunk;
}
uint32_t ObjectFlags14(Fake *self, const uint32_t *)
{
    Event("%s state flags 14", Name(self).c_str());
    return ConfigOf(self).flags14;
}
uint32_t ObjectSlot144(Fake *self, const uint32_t *)
{
    Event("%s slot 144", Name(self).c_str());
    return ConfigOf(self).s144;
}
uint32_t ObjectSlot145(Fake *self, const uint32_t *)
{
    Event("%s slot 145", Name(self).c_str());
    return ConfigOf(self).s145;
}
uint32_t ObjectLacks146(Fake *self, const uint32_t *)
{
    Event("%s lacks site flag 12", Name(self).c_str());
    return ConfigOf(self).lacks146;
}
uint32_t ObjectCornerCount(Fake *self, const uint32_t *)
{
    Event("%s corner count", Name(self).c_str());
    return uint32_t(ConfigOf(self).cornerCount);
}
uint32_t ObjectTileCount(Fake *self, const uint32_t *)
{
    Event("%s tile count", Name(self).c_str());
    return uint32_t(ConfigOf(self).tileCount);
}
uint32_t ObjectCornerRect(Fake *self, const uint32_t *a)
{
    const int32_t index = int32_t(a[1]);
    Event("%s corner rect %d", Name(self).c_str(), index);
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).cornerSegs[index & 3], 24);
    return a[0];
}
uint32_t ObjectTileRect(Fake *self, const uint32_t *a)
{
    const int32_t index = int32_t(a[1]);
    Event("%s tile rect %d", Name(self).c_str(), index);
    std::memcpy(Arg<void>(a[0]), ConfigOf(self).tileSegs[index & 3], 24);
    return a[0];
}
uint32_t ObjectShares(Fake *self, const uint32_t *a)
{
    Event("%s shares group with %s", Name(self).c_str(), Name(Arg<void>(a[0])).c_str());
    return Ask(kShares);
}
uint32_t ObjectSpatial(Fake *self, const uint32_t *a)
{
    Event("%s spatial footprint %d %d %d %s %u %u", Name(self).c_str(), int32_t(a[0]), int32_t(a[1]), int32_t(a[2]),
          a[3] ? "buffer" : "null", a[4], a[5]);
    const ObjectConfig &c = ConfigOf(self);
    auto *const buffer = Arg<RectBuffer>(a[3]);
    if (c.spatialCount) {
        auto *const block = static_cast<float *>(std::malloc(size_t(c.spatialCount) * 16));
        std::memcpy(block, c.spatial, size_t(c.spatialCount) * 16);
        buffer->mBegin = block;
        buffer->mEnd = block + 4 * c.spatialCount;
        buffer->mCapacity = buffer->mEnd;
    }
    buffer->mMinX = c.spatialExtent.x1;
    buffer->mMinY = c.spatialExtent.y1;
    buffer->mMaxX = c.spatialExtent.x2;
    buffer->mMaxY = c.spatialExtent.y2;
    return (c.spatialOk ? 1u : 0u) | c.spatialJunk;
}
uint32_t __fastcall ObjectNotify(Fake *self, void *, uint32_t kind, uint32_t id, uint32_t args, uint32_t a3, uint32_t a4)
{
    Event("%s notify %u %u %s %u %u", Name(self).c_str(), kind, id, args ? "args" : "null", a3, a4);
    return Ask(kNotify);
}
uint32_t __fastcall ObjectFlags50(Fake *self, void *)
{
    Event("%s kind 8 with placement flags 50", Name(self).c_str());
    return ConfigOf(self).flags50;
}

// the person faces
uint32_t PersonRelease(Fake *self, const uint32_t *)
{
    Event("%s release", Name(self).c_str());
    return 1;
}
uint32_t PersonData(Fake *self, const uint32_t *a)
{
    const int i = PersonIndex(self);
    Event("%s person data %#x %u", Name(self).c_str(), a[0], a[1]);
    return gCfg.object[i].personFlags[gPersonCount[i]++ & 1];
}
uint32_t PersonBody(Fake *self, const uint32_t *)
{
    Event("%s body kind", Name(self).c_str());
    return gCfg.object[PersonIndex(self)].body;
}
uint32_t PersonPet19(Fake *self, const uint32_t *)
{
    Event("%s pet 19..50", Name(self).c_str());
    return gCfg.object[PersonIndex(self)].pet19;
}
uint32_t PersonPet50(Fake *self, const uint32_t *)
{
    Event("%s pet above 50", Name(self).c_str());
    return gCfg.object[PersonIndex(self)].pet50;
}

// the tracker parts: part i is object i + 1's
uint32_t PartLead(Fake *self, const uint32_t *)
{
    Event("%s lead host", Name(self).c_str());
    return gCfg.partCount ? Word(&gPart[0]) : 0;
}
uint32_t PartNext(Fake *self, const uint32_t *)
{
    Event("%s next host", Name(self).c_str());
    const int i = PartIndex(self);
    return i + 1 < gCfg.partCount ? Word(&gPart[i + 1]) : 0;
}
uint32_t PartMain(Fake *self, const uint32_t *)
{
    Event("%s main object", Name(self).c_str());
    return Word(&gObject[1 + PartIndex(self)]);
}

void SetUpFakes()
{
    gWorld.Reset(1);
    gWorld.Set(65, 1, 0, &WorldCount);
    gWorld.Set(71, 1, 0, &WorldInside);
    gService.Reset(5);
    gService.Set(3, 1, 0, &ServiceAllocate);
    gService.Set(4, 1, 0, &ServiceFree);
    gCom.Reset(6);
    gCom.Set(3, 3, 0, &ComGetClassObject);
    gMapper.Reset(7);
    gMapper.Set(2, 0, 0, &MapperRelease);
    gMapper.Set(11, 1, 0, &MapperMask);
    for (int i = 0; i < kObjects; ++i) {
        Fake &o = gObject[i];
        o.Reset(10 + i);
        o.Set(0, 2, 0, &ObjectQi);
        o.Set(1, 0, 0, &ObjectAddRef);
        o.Set(2, 0, 0, &ObjectRelease);
        o.Set(13, 1, 0, &ObjectAttribute);
        o.Set(40, 1, 0, &ObjectPlaced);
        o.Set(42, 1, 0, &ObjectKey);
        o.Set(43, 0, 0, &ObjectFacing);
        o.Set(47, 0, 0, &ObjectId);
        o.Set(65, 2, 0, &ObjectFootprint);
        o.Set(85, 1, 0, &ObjectLead);
        o.Set(98, 0, 0, &ObjectKind);
        o.Set(99, 0, 0, &ObjectKind8Or9);
        o.Set(100, 0, 0, &ObjectSlot100);
        o.Set(101, 1, 0, &ObjectTileBytes);
        o.Set(107, 0, 0, &ObjectSlot107);
        o.Set(113, 0, 0, &ObjectRug);
        o.Set(119, 0, 0, &ObjectFlags14);
        o.Set(144, 0, 0, &ObjectSlot144);
        o.Set(145, 0, 0, &ObjectSlot145);
        o.Set(146, 0, 0, &ObjectLacks146);
        o.Set(159, 0, 0, &ObjectCornerCount);
        o.Set(161, 0, 0, &ObjectTileCount);
        o.Set(164, 2, 0, &ObjectCornerRect);
        o.Set(169, 2, 0, &ObjectTileRect);
        o.Set(176, 1, 0, &ObjectShares);
        o.Set(182, 6, 0, &ObjectSpatial);
        // The wider vtable: worldfx's slots, then 238 and 309.
        std::memset(gWide[i], 0, sizeof gWide[i]);
        std::memcpy(gWide[i], o.table, sizeof o.table);
        gWide[i][238] = reinterpret_cast<void *>(&ObjectNotify);
        gWide[i][309] = reinterpret_cast<void *>(&ObjectFlags50);
        o.vt = gWide[i];
        Fake &p = gPerson[i];
        p.Reset(20 + i);
        p.Set(2, 0, 0, &PersonRelease);
        p.Set(10, 2, 0, &PersonData);
        p.Set(21, 0, 0, &PersonBody);
        p.Set(48, 0, 0, &PersonPet19);
        p.Set(49, 0, 0, &PersonPet50);
    }
    for (int i = 0; i < kParts; ++i) {
        gPart[i].Reset(30 + i);
        gPart[i].Set(6, 0, 0, &PartLead);
        gPart[i].Set(7, 0, 0, &PartNext);
        gPart[i].Set(11, 0, 0, &PartMain);
    }
}

// ---- stand-ins (both sides) ----
std::string QuadrantWords(const worldmath::TileQuadrant *q)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "q%02x", unsigned(q->quadrant));
    return Words(q, 3) + buf;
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
    Event("%s add %s", Name(state).c_str(), Words(report, 6).c_str());
}
void __fastcall StandReset(void *state, void *)
{
    Event("%s reset", Name(state).c_str());
}
bool __cdecl StandType76(ifaces::cTSObject *object)
{
    Event("type 76 %s", Name(object).c_str());
    return Ask(kType76);
}
bool __cdecl StandType93(ifaces::cTSObject *object)
{
    Event("kind 9 type 93 %s", Name(object).c_str());
    return Ask(kType93);
}
int32_t __cdecl StandConflict(ifaces::cTSObject *subject, ifaces::cTSObject *other, const nTSWorld::WorldPoint *point,
                              const int32_t *facing, float height)
{
    Event("conflict %s %s %s%d %08x", Name(subject).c_str(), Name(other).c_str(), Words(point, 3).c_str(), *facing,
          Bits(height));
    return Ask(kConflict) ? gCfg.conflictCode : 0;
}
bool __cdecl StandTouches(const float *centre, float radius, ifaces::cTSObject *subject, const float *position,
                          const int32_t *facing, float margin)
{
    Event("touches circle %s%08x %s %s%d %08x", Words(centre, 3).c_str(), Bits(radius), Name(subject).c_str(),
          Words(position, 3).c_str(), *facing, Bits(margin));
    return Ask(kTouches);
}
bool __cdecl StandWithin(const FootprintCache *other, ifaces::cTSObject *subject, const float *position,
                         const int32_t *facing, float margin)
{
    Event("overlap within %s %s %s%d %08x", CacheName(other).c_str(), Name(subject).c_str(), Words(position, 3).c_str(),
          *facing, Bits(margin));
    return Ask(kWithin);
}
void *__cdecl StandTileObject(int32_t index, const WorldTile *tile, int32_t footprints)
{
    Event("tile object %d %s%d", index, Words(tile, 3).c_str(), footprints);
    const uint8_t pick = gCfg.objectAt[uint32_t(index * 7 + tile->x * 3 + tile->y * 5 + tile->level) & 15];
    return pick ? &gObject[pick] : nullptr;
}
bool __cdecl StandAgainst(ifaces::cTSObject *subject, ifaces::cTSObject *other, const float *position,
                          const int32_t *facing, float height, float margin, uint32_t options,
                          const FootprintCache *footprint, SnapState *state, bool *valid)
{
    Event("against %s %s %s%d %08x %08x %u %s %s valid %u", Name(subject).c_str(), Name(other).c_str(),
          Words(position, 3).c_str(), *facing, Bits(height), Bits(margin), options, CacheName(footprint).c_str(),
          Name(state).c_str(), unsigned(*valid));
    if (Ask(kNeighbour)) return true;
    *valid = false;
    return state != nullptr;
}
bool __cdecl StandGroundSite(ifaces::cTSObject *subject, const nTSWorld::WorldPoint *point, const int32_t *facing,
                             SnapState *state)
{
    Event("ground and site %s %s%d %s", Name(subject).c_str(), Words(point, 3).c_str(), *facing, Name(state).c_str());
    return Ask(kGround);
}
bool __cdecl StandWalls(ifaces::cTSObject *subject, const float *position, const int32_t *facing, SnapState *state)
{
    Event("walls %s %s%d %s", Name(subject).c_str(), Words(position, 3).c_str(), *facing, Name(state).c_str());
    return Ask(kWalls);
}
bool __cdecl StandNeighbours(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float height,
                             float margin, uint32_t options, SnapState *state)
{
    Event("neighbours %s %s%d %08x %08x %u %s", Name(subject).c_str(), Words(position, 3).c_str(), *facing,
          Bits(height), Bits(margin), options, Name(state).c_str());
    return Ask(kNeighbours);
}
bool __cdecl StandDeck4(const worldmath::TileQuadrant *tile)
{
    Event("deck kind 4 %s", QuadrantWords(tile).c_str());
    return Ask(kDeck4);
}
bool __cdecl StandKind8Object(ifaces::cTSObject *object)
{
    Event("kind 8 object %s", Name(object).c_str());
    return Ask(kKind8Object);
}
bool StandValidate(const char *what, Query q, const void *subject, const float *position, const int32_t *facing,
                   float size, float size2, uint32_t word, SnapState *state)
{
    Event("%s %s %s%d %08x %08x %08x %s", what, Name(subject).c_str(), Words(position, 3).c_str(), *facing, Bits(size),
          Bits(size2), word, Name(state).c_str());
    return Ask(q);
}
bool __cdecl StandSteps(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float size,
                        float size2, uint32_t word, SnapState *state)
{
    return StandValidate("steps", kSteps, subject, position, facing, size, size2, word, state);
}
bool __cdecl StandSingle(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float size,
                         float size2, uint32_t word, SnapState *state)
{
    return StandValidate("single", kSingle, subject, position, facing, size, size2, word, state);
}
float *__cdecl StandOffset(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing)
{
    Event("offset from lead %s %d", Name(part).c_str(), *facing);
    std::memcpy(out, gCfg.partOffset[PartIndex(part) < 0 ? 0 : PartIndex(part)], 12);
    return out;
}
void __cdecl StandEdges(ifaces::cTSObject *subject, const int32_t *facing, const float *offset, TileEdgeSegmentSet *out)
{
    Event("tile edges %s %d %s", Name(subject).c_str(), *facing, Words(offset, 3).c_str());
    const ObjectConfig &c = ConfigOf(subject);
    for (int i = 0; i < c.edgeCount; ++i) {
        worldstructure::WallSegment segment;
        std::memcpy(&segment, c.edges[i], 24);
        out->insert(segment);
    }
}
bool __cdecl StandType5(ifaces::cTSObject *object)
{
    Event("definition type 5 %s", Name(object).c_str());
    return Ask(kType5);
}
bool __cdecl StandOnDeck(ifaces::cTSObject *object, const float *position)
{
    Event("on deck foundation %s %s", Name(object).c_str(), Words(position, 3).c_str());
    return Ask(kOnDeck);
}
bool __cdecl StandShared(const TileEdgeSegmentSet *segments, SnapState *state)
{
    std::string words;
    for (const worldstructure::WallSegment &segment : *segments) words += Words(&segment, 6) + "| ";
    Event("shared ends n%zu %s%s", segments->size(), words.c_str(), Name(state).c_str());
    return Ask(kShared);
}

// The report plumbing every test needs.
struct ReportStandIns {
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn add{0x7f0720, shape::MemberCode(&SnapState::Add), &StandAdd};
    shape::StandIn reset{0x7f0ad0, shape::MemberCode(&SnapState::Reset), &StandReset};
};

// The cells the functions read: the world DB, the allocator service, the director (each guard marked done) and the
// cached singleton the original's discarded GetCachedSingletonC call reads (ours omits that call).
struct Cells {
    worldfx::Scope scope;
    Cells()
    {
        scope.Set(worldfx::kWorldDbCell, &gWorld);
        scope.Set(0x10c95d4, &gService);
        scope.SetWord(0x10c95d8, 0x80000000u);
        gDirectorTable[12] = reinterpret_cast<void *>(&DirectorCom);
        scope.Set(0x10c9390, gDirectorTable);
        scope.SetWord(0x10c93f4, 0x80000000u);
        scope.Set(0x10cc290, gSingleton);
    }
};

// ---- random configurations ----
Rect RandomRect(Rng &rng)
{
    Rect r;
    r.x1 = rng.Quarter(-1, 16);
    r.y1 = rng.Quarter(-1, 16);
    if (rng.Chance(10)) {
        r.x2 = r.x1 - rng.Quarter(0, 3); // empty in x
        r.y2 = r.y1 + rng.Quarter(0, 8);
    } else if (rng.Chance(8)) {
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
    if (!count || rng.Chance(20)) return RandomRect(rng);
    Rect u = rects[0];
    for (int i = 1; i < count; ++i) {
        u.x1 = u.x1 < rects[i].x1 ? u.x1 : rects[i].x1;
        u.y1 = u.y1 < rects[i].y1 ? u.y1 : rects[i].y1;
        u.x2 = u.x2 > rects[i].x2 ? u.x2 : rects[i].x2;
        u.y2 = u.y2 > rects[i].y2 ? u.y2 : rects[i].y2;
    }
    return u;
}

// A rectangle about the object for slot 182: on the 1/8 grid or off it, now and then narrow or inside out.
Rect SpatialRect(Rng &rng)
{
    const float fractions[] = {0.0f, 0.125f, 0.03f, 0.07f, 0.0625f, 0.01f, 0.2f, 0.11f};
    Rect r;
    r.x1 = float(int32_t(rng.Below(5)) - 2) * 0.5f + fractions[rng.Below(8)];
    r.y1 = float(int32_t(rng.Below(5)) - 2) * 0.5f + fractions[rng.Below(8)];
    const float widths[] = {0.0f, 0.03f, 0.05f, 0.0625f, 0.1f, 0.25f, 0.5f, 1.0f, 1.3f, -0.2f};
    r.x2 = r.x1 + widths[rng.Below(10)];
    r.y2 = r.y1 + widths[rng.Below(10)];
    return r;
}

// One six-word segment (x, y, level bits, x, y, level bits) from a small pool, so segments repeat, now and then a hair off.
void RandomSegment(Rng &rng, float *s)
{
    for (int i = 0; i < 6; ++i)
        s[i] = i % 3 == 2 ? FromBits(rng.Below(2)) : float(int32_t(rng.Below(3)) - 1) * 0.5f;
    if (rng.Chance(10)) s[rng.Chance(50) ? 0 : 4] += rng.Chance(50) ? 0.0005f : 0.01f;
}

int32_t RandomLevel(Rng &rng)
{
    return int32_t(rng.Below(5)) - 1;
}

ObjectConfig RandomObject(Rng &rng)
{
    ObjectConfig c{};
    c.attr62 = uint16_t(rng.Chance(40) ? 1 : rng.Chance(20) ? rng.Next() : 0);
    c.attr28 = uint16_t(rng.Chance(30) ? 0x4000 : 0) | uint16_t(rng.Chance(10) ? rng.Next() & 0xbfff : 0);
    const uint16_t kinds4[] = {0, 1, 2, 3, 0x10, 0xffff};
    c.attr4 = kinds4[rng.Below(6)];
    const uint16_t types[] = {0x6b, 0x68, 0x76, 0x4b, 0x16b};
    c.attr3b = rng.Chance(70) ? types[rng.Below(5)] : uint16_t(rng.Next());
    c.attrJunk = rng.Chance(30) ? 0xdead0000u : 0;
    const int32_t kinds[] = {2, 2, 8, 8, 9, 0, 5};
    c.kind = kinds[rng.Below(7)];
    c.kind8Or9 = rng.Chance(60);
    c.isPerson = rng.Chance(50);
    const uint16_t personBits[] = {0, 2, 0x20, 0x22, 0x10};
    c.personFlags[0] = personBits[rng.Below(5)];
    c.personFlags[1] = rng.Chance(70) ? c.personFlags[0] : personBits[rng.Below(5)];
    const uint32_t bodies[] = {2, 4, 8, 1, 0};
    c.body = bodies[rng.Below(5)];
    c.pet19 = rng.Chance(40);
    c.pet50 = rng.Chance(30);
    for (uint8_t &b : c.tile) b = uint8_t(rng.Below(3));
    c.key[0] = rng.Quarter(-1, 16);
    c.key[1] = rng.Quarter(-1, 16);
    c.key[2] = FromBits(uint32_t(RandomLevel(rng)));
    c.placed[0] = rng.Quarter(-2, 30);
    c.placed[1] = rng.Quarter(-2, 30);
    c.placed[2] = FromBits(uint32_t(RandomLevel(rng)));
    c.facing = rng.Chance(90) ? int32_t(rng.Below(8)) : int32_t(rng.Below(20)) - 10;
    c.id = uint16_t(rng.Below(50));
    c.flags14 = uint8_t(rng.Chance(30) ? 1 : 0) | uint8_t(rng.Chance(10) ? 0x40 : 0);
    c.s144 = rng.Chance(30);
    c.s145 = rng.Chance(60);
    c.lacks146 = rng.Chance(60);
    c.s100 = rng.Chance(40);
    c.s107 = rng.Chance(40);
    c.flags50 = rng.Chance(30);
    c.rug = uint16_t(rng.Chance(50) ? 2 : rng.Below(5));
    c.rectCount = int(rng.Below(5));
    for (int i = 0; i < c.rectCount; ++i) c.rects[i] = RandomRect(rng);
    c.extent = UnionOf(c.rects, c.rectCount, rng);
    const float leads[] = {0.0f, 0.5f, -0.5f, 1.0f, 0.49f, 1.5f, -1.5f, 2.25f};
    c.lead[0] = leads[rng.Below(8)];
    c.lead[1] = leads[rng.Below(8)];
    c.lead[2] = FromBits(rng.Below(3));
    c.spatialOk = rng.Chance(80);
    c.spatialJunk = rng.Chance(30) ? 0x12345600u : 0;
    c.spatialCount = int(rng.Below(7));
    for (int i = 0; i < c.spatialCount; ++i) c.spatial[i] = SpatialRect(rng);
    c.spatialExtent = RandomRect(rng);
    c.tileCount = int32_t(rng.Below(5));
    c.cornerCount = int32_t(rng.Below(5));
    for (auto &s : c.tileSegs) RandomSegment(rng, s);
    for (auto &s : c.cornerSegs) RandomSegment(rng, s);
    c.edgeCount = int(rng.Below(3));
    for (auto &s : c.edges) RandomSegment(rng, s);
    return c;
}

Config RandomConfig(Rng &rng)
{
    Config c{};
    for (ObjectConfig &o : c.object) o = RandomObject(rng);
    for (uint32_t &m : c.mask) m = rng.Mask();
    const int32_t codes[] = {0xc, 0x17, 0x2a};
    c.conflictCode = codes[rng.Below(3)];
    c.kindMask = rng.Chance(50) ? 1u : rng.Chance(50) ? 0u : rng.Next();
    for (uint8_t &o : c.objectAt) o = uint8_t(rng.Chance(40) ? 0 : 1 + rng.Below(5));
    for (uint8_t &n : c.counts) n = uint8_t(rng.Below(4));
    c.partCount = int(rng.Below(kParts));
    c.trackerIndex = int(rng.Below(kParts));
    for (auto &offset : c.partOffset) {
        offset[0] = float(int32_t(rng.Below(5)) - 2);
        offset[1] = float(int32_t(rng.Below(5)) - 2);
        offset[2] = FromBits(rng.Below(2));
    }
    return c;
}

int32_t RandomFacing(Rng &rng)
{
    return rng.Chance(90) ? int32_t(rng.Below(8)) : int32_t(rng.Below(20)) - 10;
}

void RandomPosition(Rng &rng, float *position)
{
    position[0] = rng.Quarter(-1, 24);
    position[1] = rng.Quarter(-1, 24);
    position[2] = FromBits(uint32_t(RandomLevel(rng)));
}

// ---- the comparison ----
// Runs `call` once on each side with the same configuration; compares the result, `bytes` (filled by `call`) and the
// events.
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
        std::memset(gPersonCount, 0, sizeof gPersonCount);
        gEvents.clear();
        results[side] = call(side == 1, bytes[side]);
        events[side] = gEvents;
    }
    ++ctx.cases;
    if (results[0] != results[1]) ctx.Fail("trial %u: result %u vs %u", trial, results[0], results[1]);
    if (bytes[0] != bytes[1]) ctx.Fail("trial %u: out %s vs %s", trial, bytes[0].c_str(), bytes[1].c_str());
    if (events[0] != events[1])
        ctx.Fail("trial %u: events differ %s", trial, FirstDifference(events[0], events[1]).c_str());
}

} // namespace placement_final_test

using namespace placement_final_test;

DIFF_TEST(WorldObjectPlacementFinal_CollectFootprintRects, 0x7e95b0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, int32_t, uint32_t, FootprintCache *);
    const Fn original = ctx.Original<Fn>(0x7e95b0);
    Cells cells;
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 2654435761u + 11u};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        if (rng.Chance(40)) position[0] += float(rng.Below(8)) * 0.03f;
        if (rng.Chance(40)) position[1] += float(rng.Below(8)) * 0.03f;
        const int32_t facing = RandomFacing(rng);
        const int32_t layer = rng.Chance(50) ? 0 : 2;
        const uint32_t allCells = rng.Chance(70) ? rng.Below(2) : rng.Next();
        // The cache it fills: empty, or holding rectangles in a block of some capacity.
        const int capacity = rng.Chance(40) ? 0 : 1 + int(rng.Below(6));
        const int held = capacity ? int(rng.Below(uint32_t(capacity) + 1)) : 0;
        const Rect start = RandomRect(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &bytes) {
            FootprintCache out{};
            if (capacity) {
                out.mBegin = static_cast<float *>(std::malloc(size_t(capacity) * 16));
                for (int i = 0; i < held; ++i) std::memcpy(out.mBegin + 4 * i, &start, 16);
                out.mEnd = out.mBegin + 4 * held;
                out.mCapacity = out.mBegin + 4 * capacity;
            }
            out.mMinX = start.x1;
            out.mMinY = start.y1;
            out.mMaxX = start.x2;
            out.mMaxY = start.y2;
            const bool result = isOurs ? ObjectPlacement::CollectFootprintRects(Object(0), position, &facing, layer,
                                                                                allCells, &out)
                                       : original(Object(0), position, &facing, layer, allCells, &out);
            char buf[48];
            std::snprintf(buf, sizeof(buf), "n%d cap%d: ", int(out.mEnd - out.mBegin) / 4,
                          int(out.mCapacity - out.mBegin) / 4);
            bytes = buf + Words(&out.mMinX, 4);
            if (out.mBegin) bytes += Words(out.mBegin, int(out.mEnd - out.mBegin));
            std::free(out.mBegin);
            return uint32_t(result);
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_FootprintsOverlap, 0x7e78a0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, ifaces::cTSObject *, const int32_t *);
    const Fn original = ctx.Original<Fn>(0x7e78a0);
    shape::StandIn type76{0x67c160, &ObjectPlacement::ObjectTraits::IsPlacementType76, &StandType76};
    Cells cells;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 40503u + 17u};
        Config config = RandomConfig(rng);
        // Shared segments: copy some of the subject's into the other's, now and then reversed.
        ObjectConfig &a = config.object[0];
        ObjectConfig &b = config.object[1];
        if (rng.Chance(50)) b.facing = 0;
        for (int i = 0; i < 4; ++i) {
            if (!rng.Chance(40)) continue;
            float *from = rng.Chance(50) ? a.tileSegs[rng.Below(4)] : a.cornerSegs[rng.Below(4)];
            float *to = rng.Chance(50) ? b.tileSegs[i] : b.cornerSegs[i];
            if (rng.Chance(50)) {
                std::memcpy(to, from, 24);
            } else {
                std::memcpy(to, from + 3, 12);
                std::memcpy(to + 3, from, 12);
            }
        }
        const int32_t facing = rng.Chance(50) ? 0 : RandomFacing(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::FootprintsOverlap(Object(0), Object(1), &facing)
                                   : original(Object(0), Object(1), &facing));
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_ValidateAgainstNeighbour, 0x7eced0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, ifaces::cTSObject *, const float *, const int32_t *, float, float,
                               uint32_t, const FootprintCache *, SnapState *, bool *);
    const Fn original = ctx.Original<Fn>(0x7eced0);
    ReportStandIns reports;
    shape::StandIn conflict{0x7eb8a0, &ObjectPlacement::ObjectConflictCode, &StandConflict};
    shape::StandIn touches{0x7e5fd0, &ObjectPlacement::FootprintTouchesCircle, &StandTouches};
    shape::StandIn within{0x7e6630, &ObjectPlacement::FootprintsOverlapWithin, &StandWithin};
    shape::StandIn type93{0x7e7180, &ObjectPlacement::ObjectTraits::IsKind9DefinitionType93, &StandType93};
    Cells cells;
    for (uint32_t trial = 0; trial < 8000; ++trial) {
        Rng rng{trial * 2246822519u + 23u};
        Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        // The other on the subject's tile, often.
        if (rng.Chance(50)) {
            int32_t tile[3];
            int8_t bytes[3];
            worldmath::TileToBytes(bytes, worldmath::PositionToTile(tile, position));
            std::memcpy(config.object[1].tile, bytes, 3);
            if (rng.Chance(20)) config.object[1].tile[rng.Below(3)] ^= 1;
        }
        // People and kind 8 objects more often than the random kinds give.
        if (rng.Chance(30)) config.object[0].kind = 2;
        if (rng.Chance(30)) config.object[1].kind = rng.Chance(50) ? 2 : 8;
        // The other near the position, so the circle and distance tests go both ways (0.283 is the people's spacing).
        const float nearby[] = {0.0f, 0.1f, 0.2f, 0.25f, 0.28f, 0.283f, 0.285f, 0.3f, 0.5f, 1.0f};
        if (rng.Chance(60)) {
            config.object[1].key[0] = position[0] + nearby[rng.Below(10)] * (rng.Chance(50) ? 1.0f : -1.0f);
            config.object[1].key[1] = position[1] + (rng.Chance(30) ? 0.0f : nearby[rng.Below(10)]) *
                                                        (rng.Chance(50) ? 1.0f : -1.0f);
        }
        // The subject's definition key (where a pet's head starts) near the position too.
        if (rng.Chance(50)) {
            config.object[0].key[0] = position[0] + nearby[rng.Below(10)] * (rng.Chance(50) ? 1.0f : -1.0f);
            config.object[0].key[1] = position[1] + nearby[rng.Below(10)] * (rng.Chance(50) ? 1.0f : -1.0f);
        }
        for (int k = 0; k < 2; ++k) {
            if (!rng.Chance(50)) continue;
            // Rectangles around the position (the subject's) or the other's key (the other's).
            ObjectConfig &o = config.object[k];
            const float *at = k ? o.key : position;
            o.rectCount = 1 + int(rng.Below(3));
            for (int i = 0; i < o.rectCount; ++i) {
                o.rects[i].x1 = at[0] - rng.Quarter(-1, 6);
                o.rects[i].y1 = at[1] - rng.Quarter(-1, 6);
                o.rects[i].x2 = o.rects[i].x1 + rng.Quarter(0, 8);
                o.rects[i].y2 = o.rects[i].y1 + rng.Quarter(0, 8);
            }
            o.extent = UnionOf(o.rects, o.rectCount, rng);
        }
        const int32_t facing = RandomFacing(rng);
        const float height = rng.Chance(50) ? 0.0f : rng.Quarter(0, 8);
        const float margins[] = {0.0f, 0.1f, 0.25f, -0.25f, 0.5f};
        const float margin = margins[rng.Below(5)];
        uint32_t options = rng.Chance(80) ? rng.Below(8) : rng.Next();
        // One trial in five: a person with nothing letting the pair pass, so the people's spacing or a pet's head
        // decides. The distances sit on either side of the spacing and of each head reach.
        if (rng.Chance(20)) {
            ObjectConfig &subjectCfg = config.object[0];
            ObjectConfig &otherCfg = config.object[1];
            subjectCfg.isPerson = true;
            subjectCfg.s144 = otherCfg.s144 = false;
            subjectCfg.s145 = otherCfg.s145 = true;
            subjectCfg.flags14 = otherCfg.flags14 = 0;
            config.mask[kShares] = 0;
            config.mask[kNotify] = 0;
            if (rng.Chance(40)) {
                // Two people a spacing apart along x (an exact distance from x = 0).
                const float spacings[] = {0.28f, 0.283f, 0.285f};
                subjectCfg.kind = otherCfg.kind = 2;
                position[0] = 0.0f;
                otherCfg.key[0] = spacings[rng.Below(3)] * (rng.Chance(50) ? 1.0f : -1.0f);
                otherCfg.key[1] = position[1];
            } else {
                // A pet facing notch 0 (its head toward -y) with one rectangle of the other's ahead of its head.
                const float gaps[] = {0.55f, 0.58f, 0.62f, 0.75f, 0.78f, 0.82f};
                const uint32_t bodies[] = {2, 4, 8};
                subjectCfg.kind = 0;
                subjectCfg.flags50 = false;
                subjectCfg.pet19 = true;
                subjectCfg.body = bodies[rng.Below(3)];
                subjectCfg.facing = 0;
                subjectCfg.key[0] = position[0] + 3.0f;
                subjectCfg.key[1] = position[1];
                otherCfg.kind = 5;
                otherCfg.attr28 = 0;
                otherCfg.flags50 = false;
                otherCfg.rectCount = 1;
                otherCfg.rects[0].x1 = subjectCfg.key[0] - 0.5f;
                otherCfg.rects[0].x2 = subjectCfg.key[0] + 0.5f;
                otherCfg.rects[0].y2 = subjectCfg.key[1] - gaps[rng.Below(6)] - margin;
                otherCfg.rects[0].y1 = otherCfg.rects[0].y2 - 1.0f;
                otherCfg.extent = otherCfg.rects[0];
                options |= 5u; // bits 0 (a person against the footprint) and 2 (a pet's head)
            }
        }
        const bool withState = rng.Chance(60);
        const bool validBefore = rng.Chance(80);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &bytes) {
            // The subject's footprint as ValidateNeighbours hands it over (slot 65's cache), filled without logging.
            const size_t mark = gEvents.size();
            int32_t turned = facing;
            Object(0)->GetFootprintRects(position, &turned);
            gEvents.resize(mark);
            SnapState *const state = withState ? State() : nullptr;
            bool valid = validBefore;
            bool *const validOut = &valid;
            const bool result =
                isOurs ? ObjectPlacement::ValidateAgainstNeighbour(Object(0), Object(1), position, &facing, height,
                                                                   margin, options, &gCache[0], state, validOut)
                       : original(Object(0), Object(1), position, &facing, height, margin, options, &gCache[0], state,
                                  validOut);
            uint8_t validByte;
            std::memcpy(&validByte, &valid, 1); // the byte as stored
            bytes = "valid " + std::to_string(validByte);
            return uint32_t(result);
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_ValidateNeighbours, 0x7edf60)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, float, float, uint32_t, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7edf60);
    shape::StandIn against{0x7eced0, &ObjectPlacement::ValidateAgainstNeighbour, &StandAgainst};
    shape::StandIn tileObject{0x7e3690, &worldobjects::TileObject, &StandTileObject};
    Cells cells;
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 3266489917u + 29u};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        if (rng.Chance(30)) position[0] += 0.01f;
        const int32_t facing = RandomFacing(rng);
        const float height = rng.Quarter(0, 8);
        const float margin = rng.Chance(50) ? 0.0f : 0.25f;
        const uint32_t options = rng.Below(8);
        const bool withState = rng.Chance(60);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            SnapState *const state = withState ? State() : nullptr;
            return uint32_t(isOurs ? ObjectPlacement::ValidateNeighbours(Object(0), position, &facing, height, margin,
                                                                         options, state)
                                   : original(Object(0), position, &facing, height, margin, options, state));
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_ValidateSteps, 0x7ebde0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, float, float, uint32_t, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7ebde0);
    ReportStandIns reports;
    shape::StandIn ground{0x7ebff0, &ObjectPlacement::ValidateGroundAndSite, &StandGroundSite};
    shape::StandIn walls{0x7eeb20, &ObjectPlacement::ValidateWalls, &StandWalls};
    shape::StandIn neighbours{0x7edf60, &ObjectPlacement::ValidateNeighbours, &StandNeighbours};
    Cells cells;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 668265263u + 31u};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        const int32_t facing = RandomFacing(rng);
        const float size = rng.Quarter(0, 8), size2 = rng.Quarter(0, 4);
        const uint32_t word = rng.Chance(50) ? rng.Below(8) : rng.Next();
        const bool withState = rng.Chance(60);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            SnapState *const state = withState ? State() : nullptr;
            return uint32_t(isOurs ? ObjectPlacement::ValidateSteps(Object(0), position, &facing, size, size2, word, state)
                                   : original(Object(0), position, &facing, size, size2, word, state));
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_ValidateSingle, 0x7e8d10)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, float, float, uint32_t, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7e8d10);
    ReportStandIns reports;
    shape::StandIn steps{0x7ebde0, &ObjectPlacement::ValidateSteps, &StandSteps};
    shape::StandIn deck4{0x7e0920, &worldheights::IsDeckFoundationKind4Tile, &StandDeck4};
    shape::StandIn kind8{0x7e1820, &worldheights::IsKind8Object, &StandKind8Object};
    Cells cells;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 374761393u + 37u};
        const Config config = RandomConfig(rng);
        // Around a tile's centre: on it, a hair off (inside and outside NearlyEqual's tolerance) or well off.
        const float offsets[] = {0.0f, 0.0f, 0.00005f, -0.00005f, 0.0002f, -0.002f, 0.01f, 0.25f};
        float position[3];
        position[0] = float(int32_t(rng.Below(20)) - 2) + 0.5f + offsets[rng.Below(8)];
        position[1] = float(int32_t(rng.Below(20)) - 2) + 0.5f + offsets[rng.Below(8)];
        position[2] = FromBits(uint32_t(RandomLevel(rng)));
        if (rng.Chance(10)) position[2] = float(rng.Below(3)); // a level word that is not the tile's
        const int32_t facing = RandomFacing(rng);
        const float size = rng.Quarter(0, 8), size2 = rng.Quarter(0, 4);
        const uint32_t word = rng.Below(8);
        const bool withState = rng.Chance(60);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            SnapState *const state = withState ? State() : nullptr;
            return uint32_t(isOurs ? ObjectPlacement::ValidateSingle(Object(0), position, &facing, size, size2, word,
                                                                     state)
                                   : original(Object(0), position, &facing, size, size2, word, state));
        });
    }
}

DIFF_TEST(WorldObjectPlacementFinal_ValidateMultiTile, 0x7e84b0)
{
    using Fn = bool(__cdecl *)(ifaces::ObjectTrackerHost *, const float *, const int32_t *, float, float, uint32_t,
                               SnapState *);
    const Fn original = ctx.Original<Fn>(0x7e84b0);
    ReportStandIns reports;
    shape::StandIn offset{0x7e72b0, &ObjectPlacement::PartOffsetFromLead, &StandOffset};
    shape::StandIn single{0x7e8d10, &ObjectPlacement::ValidateSingle, &StandSingle};
    shape::StandIn edges{0x7e5e20, &ObjectPlacement::CollectTileEdgeSegments, &StandEdges};
    shape::StandIn type5{0x7e20f0, &worldheights::IsDefinitionType5, &StandType5};
    shape::StandIn onDeck{0x7e2130, &worldheights::ObjectOnDeckFoundation, &StandOnDeck};
    shape::StandIn shared{0x7e73f0, &ObjectPlacement::ReportSharedSegmentEnds, &StandShared};
    Cells cells;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 2654435761u + 41u};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        const int32_t facing = RandomFacing(rng);
        const float size = rng.Quarter(0, 8), size2 = rng.Quarter(0, 4);
        const uint32_t word = rng.Below(8);
        const bool withState = rng.Chance(60);
        auto *const tracker = reinterpret_cast<ifaces::ObjectTrackerHost *>(&gPart[config.trackerIndex]);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            SnapState *const state = withState ? State() : nullptr;
            return uint32_t(isOurs ? ObjectPlacement::ValidateMultiTile(tracker, position, &facing, size, size2, word,
                                                                        state)
                                   : original(tracker, position, &facing, size, size2, word, state));
        });
    }
}
