// Differential tests for the wall and footprint checks of object placement (lane 261214h,
// src/world/ObjectPlacementValidate.cpp): the original at its RVA against ours, on one shared fixture.
//
// Fixture: worldfx fakes for everything the checks call through a vtable (the world DB in its cache cell, its roofs and
// partitions, the wall graph and wall-vertex graph with their vertices and edge rings, the object and its info, master
// and definition, the tracker hosts of PartOffsetFromLead), all answering from one random Config per trial (answers that
// change call by call come from per-call bit masks). Every call is logged by the fake as an event, its arguments
// followed through the pointers (a pointer into the stack logs as "" and non-stack as "!", since the two sides' stack
// buffers sit at different addresses).
// Stood in on both sides (shape::StandIn) and logged the same way: the catalog queries (0x7ef6c0, 0x7ef920, 0x7ef760,
// 0x7ef470, 0x7ef430, 0x7ef8e0, answering from a table of eight ids), the ground height of the report constructors
// (0x7dddc0) and SnapState's Add / Reset / FindPosition (0x7f0720 / 0x7f0ad0 / 0x7f0b60: Add logs the report's
// bytes). The callees inside this lane (IsHalfTileFromEdge, ReportWallHungObject, ObjectClearOfRoofs and the three checks
// ValidateWalls calls) run for real on each side: the original's at their RVAs, ours as ours.
//
// Compared: the result, the bytes written (PartOffsetFromLead's out), and the event log in order.
//
// Narrowing (docs/lane/test.md):
// - PartOffsetFromLead is given a non-null lead host always (GetLeadHost returns `this` when no lead is set).
// - IsHalfTileFromEdge is tested over the real quadrant/mount-mask domain (0x01..0x08, 0x10..0x80, 0x100..0x800);
//   its sole caller ValidateWallMounts passes only quadrant bits, so stray default-switch inputs are unreachable.
// - Positions are quarter-tile values on small tiles.
#include "code_patch.h"
#include "difftest.h"
#include "worldfx.h"

#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "world/ObjectPlacementChecks.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <windows.h>

using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using nGZCompGeom::Vec3;
using worldfx::Fake;

namespace placement_test {

// ---- the event log ----
std::vector<std::string> gEvents;

void Event(const char *fmt, ...)
{
    char buf[160];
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

bool OnStack(uint32_t word)
{
    ULONG_PTR low, high;
    GetCurrentThreadStackLimits(&low, &high);
    return word >= low && word < high;
}

// Six words (a segment, a tile rectangle) as hex.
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
    // A quarter-tile value in [lo, lo + span / 4).
    float Quarter(int lo, uint32_t span) { return float(lo) + float(Below(span)) * 0.25f; }
};

// ---- the configuration every fake answers from ----
struct Rect {
    float x1, y1, x2, y2;
};

struct Config {
    // the object
    bool hasInfo, hasMaster, hasDefinition;
    bool field45Ok, flagsOk;
    int32_t field45, flags;
    int32_t definitionField45; // slot 115
    bool kind8Or9, slot107;
    uint16_t attribute, placementFlags;
    int32_t tileCount;
    float tileRects[4][6];
    Rect rects[4];
    int rectCount;
    Rect bounds;
    // the world
    float wallHeight;
    uint32_t roofClear;  // bit i: the i-th IsClearOfRoofs call answers true
    uint32_t hasWall;    // bit i: the i-th HasWallSegment call
    uint32_t wallIds[6]; // the i-th GetWallId call's answer (i mod 6)
    bool onDiagonal;
    uint32_t wallInRect; // bit i: the i-th WallInRect call
    uint32_t found[6];   // what WallInRect writes when it answers true
    uint32_t vertexFound; // bit i: the i-th FindVertex call finds a vertex
    int ringLength[4];
    float farEnds[4][4][3];
    // the catalog, by id (ids 0..7)
    uint8_t dividesKind2[8], queryB[8], kind1Or3[8], fenceDivides[8], role2[8];
    float fenceHeight[8];
    // the snap state
    bool findAnswer;
    float findAt[3];
    // the tracker hosts
    int32_t partTile[3], leadTile[3];
    bool leadIsSelf;
};

Config gCfg;
struct Counters {
    int roof, hasWall, wallId, wallInRect, findVertex;
} gCount;

// ---- the fakes ----
Fake &gWorld = worldfx::gWorldDb;
Fake gRoof, gPartitions, gWalls, gVertexGraph, gObject, gInfo, gMaster, gDefinition, gPart, gLead;
Fake gVertex[4], gEdge[4][4], gFar[4][4];
FootprintCache gFootprint;
Rect gRectStore[4];
alignas(8) uint8_t gState[0x40]; // the SnapState the checks are given (only its address is used: Add etc. are stood in)

template <class T> uint32_t Word(T *p)
{
    return uint32_t(reinterpret_cast<uintptr_t>(p));
}
template <class T> T *Arg(uint32_t word)
{
    return reinterpret_cast<T *>(uintptr_t(word));
}

uint32_t WorldRoofs(Fake *, const uint32_t *)
{
    Event("world roofs");
    return Word(&gRoof);
}
uint32_t WorldPartitions(Fake *, const uint32_t *)
{
    Event("world partitions");
    return Word(&gPartitions);
}
float WorldWallHeight(Fake *, const uint32_t *)
{
    Event("world wall height");
    return gCfg.wallHeight;
}

uint32_t RoofClear(Fake *, const uint32_t *a)
{
    const float *p = Arg<const float>(a[1]);
    const int call = gCount.roof++;
    Event("roof clear %08x %s%s %u", a[0], OnStack(a[1]) ? "" : "!", Words(p, 3).c_str(), a[2] & 0xff);
    return (gCfg.roofClear >> (call & 31)) & 1;
}

uint32_t GraphForKind(Fake *, const uint32_t *a)
{
    Event("graph %d", int32_t(a[0]));
    if (a[0] == 5) return Word(&gWalls);
    if (a[0] == 6) return Word(&gVertexGraph);
    return 0;
}
uint32_t HasWallSegment(Fake *, const uint32_t *a)
{
    const int call = gCount.hasWall++;
    Event("has wall %s", Words(Arg<void>(a[0]), 6).c_str());
    return (gCfg.hasWall >> (call & 31)) & 1;
}
uint32_t WallOnDiagonal(Fake *, const uint32_t *a)
{
    Event("diagonal %s", Words(Arg<void>(a[0]), 3).c_str());
    return gCfg.onDiagonal;
}
uint32_t WallId(Fake *, const uint32_t *a)
{
    const int call = gCount.wallId++;
    Event("wall id %s", Words(Arg<void>(a[0]), 6).c_str());
    return gCfg.wallIds[call % 6];
}

uint32_t WallInRect(Fake *, const uint32_t *a)
{
    const int call = gCount.wallInRect++;
    Event("wall in rect %s%d", Words(Arg<void>(a[0]), 4).c_str(), int32_t(a[1]));
    if (!((gCfg.wallInRect >> (call & 31)) & 1)) return 0;
    std::memcpy(Arg<void>(a[2]), gCfg.found, sizeof gCfg.found);
    return 1;
}

uint32_t FindVertex(Fake *, const uint32_t *a)
{
    const int call = gCount.findVertex++;
    Event("find vertex %s", Words(Arg<void>(a[0]), 3).c_str());
    return (gCfg.vertexFound >> (call & 31)) & 1 ? Word(&gVertex[call % 4]) : 0;
}
uint32_t VertexPosition(Fake *self, const uint32_t *)
{
    Event("vertex %u position", self->id);
    return 0;
}
uint32_t VertexFirstEdge(Fake *self, const uint32_t *)
{
    const unsigned v = self->id - 20;
    Event("vertex %u first edge", v);
    return Word(&gEdge[v][0]);
}
uint32_t EdgeNext(Fake *self, const uint32_t *)
{
    const unsigned v = (self->id - 100) / 10, e = (self->id - 100) % 10;
    Event("edge %u.%u next", v, e);
    return Word(&gEdge[v][(e + 1) % unsigned(gCfg.ringLength[v])]);
}
uint32_t EdgeDest(Fake *self, const uint32_t *)
{
    const unsigned v = (self->id - 100) / 10, e = (self->id - 100) % 10;
    Event("edge %u.%u dest", v, e);
    return Word(&gFar[v][e]);
}
uint32_t FarPosition(Fake *self, const uint32_t *)
{
    const unsigned v = (self->id - 200) / 10, e = (self->id - 200) % 10;
    Event("far %u.%u position", v, e);
    return Word(gCfg.farEnds[v][e]);
}

uint32_t ObjectAttribute(Fake *, const uint32_t *a)
{
    Event("object attribute %#x", a[0]);
    return gCfg.attribute;
}
uint32_t ObjectInfo(Fake *, const uint32_t *)
{
    Event("object info");
    return gCfg.hasInfo ? Word(&gInfo) : 0;
}
uint32_t ObjectFootprint(Fake *, const uint32_t *a)
{
    Event("object footprint %s%s", Words(Arg<void>(a[0]), 3).c_str(), Words(Arg<void>(a[1]), 1).c_str());
    for (int i = 0; i < gCfg.rectCount; ++i) gRectStore[i] = gCfg.rects[i];
    gFootprint.mBegin = &gRectStore[0].x1;
    gFootprint.mEnd = &gRectStore[gCfg.rectCount].x1;
    gFootprint.mCapacity = gFootprint.mEnd;
    gFootprint.mMinX = gCfg.bounds.x1;
    gFootprint.mMinY = gCfg.bounds.y1;
    gFootprint.mMaxX = gCfg.bounds.x2;
    gFootprint.mMaxY = gCfg.bounds.y2;
    return Word(&gFootprint);
}
uint32_t ObjectKind8Or9(Fake *, const uint32_t *)
{
    Event("object kind 8 or 9");
    return gCfg.kind8Or9;
}
uint32_t ObjectSlot107(Fake *, const uint32_t *)
{
    Event("object slot 107");
    return gCfg.slot107;
}
uint32_t ObjectField45(Fake *, const uint32_t *)
{
    Event("object definition field 45");
    return uint32_t(gCfg.definitionField45);
}
uint32_t ObjectPlacementFlags(Fake *, const uint32_t *)
{
    Event("object placement flags");
    return gCfg.placementFlags;
}
uint32_t ObjectTileCount(Fake *, const uint32_t *)
{
    Event("object tile count");
    return uint32_t(gCfg.tileCount);
}
uint32_t ObjectTileRect(Fake *, const uint32_t *a)
{
    const int32_t index = int32_t(a[1]);
    Event("object tile rect %d", index);
    std::memcpy(Arg<void>(a[0]), gCfg.tileRects[index & 3], 24);
    return 0;
}

uint32_t InfoMaster(Fake *, const uint32_t *)
{
    Event("info master");
    return gCfg.hasMaster ? Word(&gMaster) : 0;
}
uint32_t MasterDefinition(Fake *, const uint32_t *)
{
    Event("master definition");
    return gCfg.hasDefinition ? Word(&gDefinition) : 0;
}
uint32_t DefinitionTryField(Fake *, const uint32_t *a)
{
    Event("definition field %#x", a[0]);
    int32_t *out = Arg<int32_t>(a[1]);
    if (a[0] == 0x45 && gCfg.field45Ok) return *out = gCfg.field45, 1;
    if (a[0] == 0x4a && gCfg.flagsOk) return *out = gCfg.flags, 1;
    return 0;
}

uint32_t HostAddRef(Fake *self, const uint32_t *)
{
    Event("host %u addref", self->id);
    return 2;
}
uint32_t HostRelease(Fake *self, const uint32_t *)
{
    Event("host %u release", self->id);
    return 1;
}
uint32_t HostLead(Fake *self, const uint32_t *)
{
    Event("host %u lead", self->id);
    return gCfg.leadIsSelf ? Word(self) : Word(&gLead);
}
uint32_t HostTile(Fake *self, const uint32_t *a)
{
    Event("host %u tile", self->id);
    const int32_t *tile = self == &gLead ? gCfg.leadTile : gCfg.partTile;
    *Arg<int32_t>(a[0]) = tile[0];
    *Arg<int32_t>(a[1]) = tile[1];
    *Arg<int32_t>(a[2]) = tile[2];
    return 0;
}

void SetUpFakes()
{
    gWorld.Reset(1);
    gWorld.Set(36, 0, 0, &WorldRoofs);
    gWorld.Set(39, 0, 0, &WorldPartitions);
    gWorld.SetFloatFn(95, 0, &WorldWallHeight);
    gRoof.Reset(2);
    gRoof.Set(40, 3, 0, &RoofClear);
    gPartitions.Reset(3);
    gPartitions.Set(40, 1, 0, &GraphForKind);
    gPartitions.Set(44, 1, 0, &HasWallSegment);
    gPartitions.Set(47, 1, 0, &WallOnDiagonal);
    gPartitions.Set(50, 1, 0, &WallId);
    gWalls.Reset(4);
    gWalls.Set(20, 3, 0, &WallInRect);
    gVertexGraph.Reset(5);
    gVertexGraph.Set(10, 1, 0, &FindVertex);
    for (unsigned v = 0; v < 4; ++v) {
        gVertex[v].Reset(20 + v);
        gVertex[v].Set(5, 0, 0, &VertexPosition);
        gVertex[v].Set(7, 0, 0, &VertexFirstEdge);
        for (unsigned e = 0; e < 4; ++e) {
            gEdge[v][e].Reset(100 + v * 10 + e);
            gEdge[v][e].Set(13, 0, 0, &EdgeNext);
            gEdge[v][e].Set(36, 0, 0, &EdgeDest);
            gFar[v][e].Reset(200 + v * 10 + e);
            gFar[v][e].Set(5, 0, 0, &FarPosition);
        }
    }
    gObject.Reset(10);
    gObject.Set(13, 1, 0, &ObjectAttribute);
    gObject.Set(61, 0, 0, &ObjectInfo);
    gObject.Set(65, 2, 0, &ObjectFootprint);
    gObject.Set(99, 0, 0, &ObjectKind8Or9);
    gObject.Set(107, 0, 0, &ObjectSlot107);
    gObject.Set(115, 0, 0, &ObjectField45);
    gObject.Set(153, 0, 0, &ObjectPlacementFlags);
    gObject.Set(161, 0, 0, &ObjectTileCount);
    gObject.Set(169, 2, 0, &ObjectTileRect);
    gInfo.Reset(11);
    gInfo.Set(27, 0, 0, &InfoMaster);
    gMaster.Reset(12);
    gMaster.Set(4, 0, 0, &MasterDefinition);
    gDefinition.Reset(13);
    gDefinition.Set(4, 2, 0, &DefinitionTryField);
    for (Fake *host : {&gPart, &gLead}) {
        host->Reset(host == &gPart ? 40 : 41);
        host->Set(1, 0, 0, &HostAddRef);
        host->Set(2, 0, 0, &HostRelease);
        host->Set(6, 0, 0, &HostLead);
        host->Set(8, 3, 0, &HostTile);
    }
    worldfx::gLogging = false;
    worldfx::gLog.clear();
}

ifaces::cTSObject *Object()
{
    return reinterpret_cast<ifaces::cTSObject *>(&gObject);
}
SnapState *State()
{
    return reinterpret_cast<SnapState *>(gState);
}

// ---- the stand-ins ----
uint8_t __cdecl StandDividesKind2(const uint32_t *id)
{
    Event("divides kind 2 %u", *id);
    return gCfg.dividesKind2[*id & 7];
}
uint8_t __cdecl StandQueryB(const uint32_t *id)
{
    Event("query b %u", *id);
    return gCfg.queryB[*id & 7];
}
bool __cdecl StandKind1Or3(const uint32_t *id)
{
    Event("kind 1 or 3 %u", *id);
    return gCfg.kind1Or3[*id & 7] != 0;
}
float __cdecl StandFenceHeight(const uint32_t *id)
{
    Event("fence height %u", *id);
    return gCfg.fenceHeight[*id & 7];
}
uint8_t __cdecl StandFenceDivides(const uint32_t *id)
{
    Event("fence divides %u", *id);
    return gCfg.fenceDivides[*id & 7];
}
bool __cdecl StandRole2(const uint32_t *id)
{
    Event("role 2 %u", *id);
    return gCfg.role2[*id & 7] != 0;
}

float *__cdecl StandGround(float *out, const float *in)
{
    Event("ground %s", Words(in, 3).c_str());
    const float answer[3] = {in[0], in[1], in[0] * 0.5f - in[1] + 0.25f};
    std::memcpy(out, answer, 12);
    return out;
}

const char *StateName(const void *state)
{
    return state == gState ? "state" : "?";
}
void __fastcall StandAdd(void *state, void *, const void *report)
{
    Event("%s add %s", StateName(state), Words(report, 6).c_str());
}
void __fastcall StandReset(void *state, void *)
{
    Event("%s reset", StateName(state));
}
bool __fastcall StandFind(const void *state, void *, int32_t code, Vec3 *out)
{
    Event("%s find %d", StateName(state), code);
    if (!gCfg.findAnswer) return false;
    std::memcpy(out, gCfg.findAt, 12);
    return true;
}

// Everything the checks reach outside the fakes, stood in on both sides for the scope.
struct StandIns {
    shape::StandIn dividesKind2{0x7ef6c0, &worldcatalog::DividesRoomKind2, &StandDividesKind2};
    shape::StandIn queryB{0x7ef920, &worldcatalog::UnidentifiedQueryB, &StandQueryB};
    shape::StandIn kind1Or3{0x7ef760, &worldcatalog::IsKind1Or3, &StandKind1Or3};
    shape::StandIn fenceHeight{0x7ef470, &worldcatalog::FenceRegionHeight, &StandFenceHeight};
    shape::StandIn fenceDivides{0x7ef430, &worldcatalog::FenceDividesRoomKind1, &StandFenceDivides};
    shape::StandIn role2{0x7ef8e0, &worldcatalog::HasGraphRole2, &StandRole2};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn add{0x7f0720, shape::MemberCode(&SnapState::Add), &StandAdd};
    shape::StandIn reset{0x7f0ad0, shape::MemberCode(&SnapState::Reset), &StandReset};
    shape::StandIn find{0x7f0b60, shape::MemberCode(&SnapState::FindPosition), &StandFind};
};

// ---- random configurations ----
Rect RandomRect(Rng &rng)
{
    Rect r;
    r.x1 = rng.Quarter(-1, 12);
    r.y1 = rng.Quarter(-1, 12);
    if (rng.Chance(15)) {
        r.x2 = r.x1 - rng.Quarter(0, 3); // empty: x2 <= x1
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

const uint32_t kEdgeBits[] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000};

Config RandomConfig(Rng &rng)
{
    Config c{};
    c.hasInfo = rng.Chance(90);
    c.hasMaster = rng.Chance(90);
    c.hasDefinition = rng.Chance(90);
    c.field45Ok = rng.Chance(85);
    c.flagsOk = rng.Chance(85);
    c.field45 = rng.Chance(70) ? 1 : int32_t(rng.Below(6));
    c.flags = rng.Chance(70) ? 0x40 : int32_t(rng.Below(0x100));
    c.definitionField45 = rng.Chance(50) ? 4 : int32_t(rng.Below(8));
    c.kind8Or9 = rng.Chance(35);
    c.slot107 = rng.Chance(40);
    c.attribute = uint16_t(rng.Chance(60) ? 0 : (rng.Next() & 0xffff));
    // The placement flags: a few edge bits (and the fence flag) at a time.
    if (!rng.Chance(8)) {
        const uint32_t count = 1 + rng.Below(4);
        for (uint32_t i = 0; i < count; ++i) c.placementFlags |= uint16_t(kEdgeBits[rng.Below(13)]);
        if (rng.Chance(10)) c.placementFlags |= uint16_t(rng.Next());
    }
    c.tileCount = int32_t(rng.Below(4));
    for (auto &rect : c.tileRects)
        for (float &word : rect) word = rng.Quarter(-2, 16);
    c.rectCount = int(rng.Below(5));
    for (int i = 0; i < c.rectCount; ++i) c.rects[i] = RandomRect(rng);
    const bool unionBounds = c.rectCount && rng.Chance(60);
    c.bounds = RandomRect(rng);
    c.wallHeight = rng.Chance(50) ? 3.0f : rng.Quarter(0, 20);
    c.roofClear = rng.Chance(30) ? 0xffffffffu : rng.Next() | (rng.Next() << 24);
    c.hasWall = rng.Chance(15) ? 0 : rng.Next() | (rng.Next() << 24);
    for (uint32_t &id : c.wallIds) id = rng.Below(8);
    c.onDiagonal = rng.Chance(50);
    c.wallInRect = rng.Chance(30) ? 0 : rng.Next() | (rng.Next() << 24);
    for (uint32_t &word : c.found) word = rng.Next() | (rng.Chance(30) ? 0x80000000u : 0);
    c.vertexFound = rng.Chance(20) ? 0 : rng.Next() | (rng.Next() << 24);
    for (int v = 0; v < 4; ++v) {
        c.ringLength[v] = 1 + int(rng.Below(4));
        for (auto &end : c.farEnds[v]) {
            end[0] = rng.Quarter(-2, 28);
            end[1] = rng.Quarter(-2, 28);
            end[2] = FromBits(rng.Below(3));
        }
    }
    // Some rect edges on a wall vertex's box edge (point +-0.05, computed as the code does: a tie) or just past it
    // (+-0.055), so the box's reach and each strict overlap comparison are pinned.
    if (rng.Chance(40)) {
        for (int i = 0; i < c.rectCount; ++i) {
            if (!rng.Chance(60)) continue;
            const float *point = c.farEnds[rng.Below(4)][rng.Below(4)];
            const float reach = rng.Chance(70) ? 0.05f : 0.055f;
            Rect &r = c.rects[i];
            const uint32_t side = rng.Below(4);
            switch (side) {
            case 0: r.x2 = point[0] - reach; r.x1 = r.x2 - 1.0f; break;
            case 1: r.x1 = point[0] + reach; r.x2 = r.x1 + 1.0f; break;
            case 2: r.y2 = point[1] - reach; r.y1 = r.y2 - 1.0f; break;
            default: r.y1 = point[1] + reach; r.y2 = r.y1 + 1.0f; break;
            }
            // Mostly spanning the point on the other axis, so only the snapped edge decides.
            if (rng.Chance(80)) {
                const int other = side < 2 ? 1 : 0;
                (other ? r.y1 : r.x1) = point[other] - 0.5f;
                (other ? r.y2 : r.x2) = point[other] + 0.5f;
            }
        }
    }
    if (unionBounds) {
        c.bounds = c.rects[0];
        for (int i = 1; i < c.rectCount; ++i) {
            c.bounds.x1 = (std::min)(c.bounds.x1, c.rects[i].x1);
            c.bounds.y1 = (std::min)(c.bounds.y1, c.rects[i].y1);
            c.bounds.x2 = (std::max)(c.bounds.x2, c.rects[i].x2);
            c.bounds.y2 = (std::max)(c.bounds.y2, c.rects[i].y2);
        }
    }
    // Now and then flat bounds through a wall vertex (zero width or height): the strict overlap test still meets the
    // vertex's box, so only the bounds' own emptiness check turns it away.
    if (rng.Chance(10)) {
        const float *point = c.farEnds[rng.Below(4)][rng.Below(4)];
        if (rng.Chance(50)) c.bounds.x1 = c.bounds.x2 = point[0];
        else c.bounds.y1 = c.bounds.y2 = point[1];
    }
    for (int id = 0; id < 8; ++id) {
        c.dividesKind2[id] = uint8_t(rng.Chance(75));
        c.queryB[id] = uint8_t(rng.Chance(75));
        c.kind1Or3[id] = uint8_t(rng.Chance(50));
        c.fenceDivides[id] = uint8_t(rng.Chance(50));
        c.role2[id] = uint8_t(rng.Chance(40));
        c.fenceHeight[id] = rng.Chance(20) ? 0.35f : rng.Quarter(0, 4);
    }
    c.findAnswer = rng.Chance(50);
    c.findAt[0] = rng.Quarter(-2, 16);
    c.findAt[1] = rng.Quarter(-2, 16);
    c.findAt[2] = FromBits(rng.Below(3));
    for (int i = 0; i < 3; ++i) {
        c.partTile[i] = int32_t(rng.Below(9)) - 2;
        c.leadTile[i] = int32_t(rng.Below(9)) - 2;
    }
    c.leadIsSelf = rng.Chance(25);
    return c;
}

// A position on a small tile (quarter steps) at level 0..2 (the level word as integer bits, as the game keeps it).
void RandomPosition(Rng &rng, float *position)
{
    position[0] = rng.Quarter(-1, 24);
    position[1] = rng.Quarter(-1, 24);
    position[2] = FromBits(rng.Chance(80) ? rng.Below(3) : rng.Next());
}

int32_t RandomFacing(Rng &rng)
{
    return rng.Chance(90) ? int32_t(rng.Below(8)) : int32_t(rng.Below(20)) - 10;
}

// ---- the comparison ----
// Runs `call` once on each side with the same configuration; compares the result, `bytes` (the words the call writes
// that the test reads, filled by `call`) and the events.
template <class Call> void CompareSides(difftest::Context &ctx, uint32_t trial, const Config &config, Call call)
{
    uint32_t results[2];
    std::string bytes[2];
    std::vector<std::string> events[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        SetUpFakes();
        gCfg = config;
        gCount = {};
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

using CheckFn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, ObjectPlacement::SnapState *);

// The four checks of the same shape (object, position, facing, state): random trials, with and without a state.
void CompareCheck(difftest::Context &ctx, uint32_t rva, CheckFn ours, uint32_t trials, uint32_t seed)
{
    worldfx::Scope scope;
    scope.Set(worldfx::kWorldDbCell, &gWorld);
    StandIns standIns;
    const CheckFn original = ctx.Original<CheckFn>(rva);
    for (uint32_t trial = 0; trial < trials; ++trial) {
        Rng rng{trial * 2654435761u + seed};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        const int32_t facing = RandomFacing(rng);
        SnapState *state = rng.Chance(70) ? State() : nullptr;
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t((isOurs ? ours : original)(Object(), position, &facing, state));
        });
    }
}

} // namespace placement_test

using namespace placement_test;

DIFF_TEST(WorldObjectPlacement_IsHalfTileFromEdge, 0x7e2b00)
{
    using Fn = bool(__cdecl *)(uint32_t, const int32_t *, const int32_t *, const float *);
    const Fn original = ctx.Original<Fn>(0x7e2b00);
    // Real quadrant and mount-mask domain (ValidateWallMounts passes only 0x01..0x08, 0x10, 0x40).
    const uint32_t kEdges[] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800};
    for (uint32_t trial = 0; trial < 20000; ++trial) {
        Rng rng{trial * 40503u + 7u};
        const uint32_t edge = kEdges[rng.Below(sizeof kEdges / sizeof kEdges[0])];
        const int32_t tile[3] = {int32_t(rng.Below(8)) - 2, int32_t(rng.Below(8)) - 2, int32_t(rng.Below(3))};
        const int32_t facing = RandomFacing(rng);
        // Near the tile: whole, half and quarter steps from its corners, so the half-tile test both holds and fails.
        const float position[3] = {float(tile[0]) + float(int32_t(rng.Below(13)) - 4) * 0.25f,
                                   float(tile[1]) + float(int32_t(rng.Below(13)) - 4) * 0.25f, FromBits(uint32_t(tile[2]))};
        ++ctx.cases;
        const bool want = original(edge, tile, &facing, position);
        const bool got = ObjectPlacement::IsHalfTileFromEdge(edge, tile, &facing, position);
        if (want != got)
            ctx.Fail("edge %#x tile (%d %d) facing %d at (%g %g): %d vs %d", edge, tile[0], tile[1], facing, position[0],
                     position[1], want, got);
    }
}

DIFF_TEST(WorldObjectPlacement_ReportWallHungObject, 0x7e5ce0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, SnapState *);
    const Fn original = ctx.Original<Fn>(0x7e5ce0);
    worldfx::Scope scope;
    StandIns standIns;
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 7919u + 3u};
        const Config config = RandomConfig(rng);
        // A wall segment: two corners, their level words as integer bits, sometimes below ground (negative).
        float segment[6];
        for (int i = 0; i < 6; ++i) {
            if (i % 3 == 2) {
                const int32_t level = rng.Chance(40) ? -int32_t(rng.Below(3)) - 1 : int32_t(rng.Below(3));
                segment[i] = FromBits(uint32_t(level));
            } else {
                segment[i] = rng.Quarter(-2, 24);
            }
        }
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ReportWallHungObject(Object(), segment, State())
                                   : original(Object(), segment, State()));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_ObjectClearOfRoofs, 0x7e69e0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *);
    const Fn original = ctx.Original<Fn>(0x7e69e0);
    worldfx::Scope scope;
    scope.Set(worldfx::kWorldDbCell, &gWorld);
    StandIns standIns;
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 104729u + 11u};
        const Config config = RandomConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        const int32_t facing = RandomFacing(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &) {
            return uint32_t(isOurs ? ObjectPlacement::ObjectClearOfRoofs(Object(), position, &facing)
                                   : original(Object(), position, &facing));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_FootprintCrossesWall, 0x7e6fa0)
{
    CompareCheck(ctx, 0x7e6fa0, &ObjectPlacement::FootprintCrossesWall, 4000, 17u);
}

DIFF_TEST(WorldObjectPlacement_FootprintTouchesWallVertex, 0x7e6ba0)
{
    CompareCheck(ctx, 0x7e6ba0, &ObjectPlacement::FootprintTouchesWallVertex, 4000, 23u);
}

DIFF_TEST(WorldObjectPlacement_PartOffsetFromLead, 0x7e72b0)
{
    using Fn = float *(__cdecl *)(float *, ifaces::ObjectTrackerHost *, const int32_t *);
    const Fn original = ctx.Original<Fn>(0x7e72b0);
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 31337u + 5u};
        const Config config = RandomConfig(rng);
        const int32_t facing = RandomFacing(rng);
        CompareSides(ctx, trial, config, [&](bool isOurs, std::string &bytes) {
            float out[3];
            std::memset(out, 0xab, sizeof out);
            auto *const part = reinterpret_cast<ifaces::ObjectTrackerHost *>(&gPart);
            float *const result = isOurs ? ObjectPlacement::PartOffsetFromLead(out, part, &facing)
                                         : original(out, part, &facing);
            bytes = Words(out, 3);
            return uint32_t(result == out);
        });
    }
}

DIFF_TEST(WorldObjectPlacement_ValidateWallMounts, 0x7ee7a0)
{
    CompareCheck(ctx, 0x7ee7a0, &ObjectPlacement::ValidateWallMounts, 6000, 29u);
}

DIFF_TEST(WorldObjectPlacement_ValidateWalls, 0x7eeb20)
{
    CompareCheck(ctx, 0x7eeb20, &ObjectPlacement::ValidateWalls, 6000, 31u);
}

// ==== The ceiling, slope, deck and awning checks (lane 261214n, src/world/ObjectPlacementChecks.cpp) ====
//
// A second fixture on the same helpers (the event log, Rng, Words): world DB slots 38 (the curved pools), 56, 59, 62,
// 70, 71 and 95, the curved-pool face (slots 10, 14), the object (slots 43, 61, 98, 116, 126), TS globals' definition
// table (slot 24; its slots 43, 49, 50, 51) and the allocator service (cell 0x10c95d4, slots 3 / 4: frees are logged by
// block). Stood in on both sides: StructureOrRoofAt 0x7e0980, IsDeckFoundationTile 0x7e0380, IsTileCeilingTooLow
// 0x7de700, AnyCornerAboveGround 0x7e2400, TileEdgeQuery 0x7f29a0 (points from the configuration, in a service block)
// and BuildFootprint 0x7eaf50 (rectangles and extent from the configuration, in a service block). Callees in this lane
// (IsCeilingAboveWallHeight under IsCeilingTooHighAt, IsWholeTileCeilingTooLow under IsCeilingTooLowAt) run for real.
//
// Narrowing (docs/verification.md, "Narrowing tests"):
// - World tiles handed to the world DB are logged by x, y and level only: the corner and neighbour tiles' segment byte
//   is uninitialised stack in the original, and none of the world DB's tile queries these checks call reads it.
// - IsDeckFoundationInsideCurvedPool is given level -1 and in-lot points, as its caller ScatterBasementPoints does.
namespace placement_test {

using nTSWorld::WorldTile;

struct CheckConfig {
    float wallHeight;
    uint32_t inside, insideCorners, aboveGround, awning; // bit i (mod 32): the i-th call of that slot answers true
    float elevation[16];                                 // the i-th GetElevation call's answer (mod 16)
    uint32_t structure, deck, ceilingLow, cornerRaised;  // the stand-ins' answers, bit i per call
    // the object
    int32_t kind, notch;
    bool kind5, hasInfo, hasDefinitions;
    uint32_t postTransform; // bit i: the i-th slot-126 call
    uint8_t definitionAnswer[4]; // slots 43, 49, 51, 50
    // the curved pool
    bool poolFound;
    int32_t poolId, poolTile[2];
    uint32_t poolDirection;
    // the footprint and the awning edges
    Rect rects[4];
    int rectCount;
    Rect bounds;
    float edges[6][2];
    int edgeCount[4]; // per TileEdgeQuery call (mod 4)
    bool edgeAnswer;
};

CheckConfig gCheck;
struct CheckCounters {
    int inside, insideCorners, aboveGround, awning, elevation, structure, deck, ceilingLow, cornerRaised, post, edges;
} gChecks;
Fake gCheckObject, gGlobals, gDefinitions, gPools, gService;
nTSSG::CurvedPoolRecord gPool;
void *gFootprintBlock, *gEdgesBlock;

bool Bit(uint32_t bits, int &counter)
{
    return (bits >> (counter++ & 31)) & 1;
}
std::string TileWords(const void *tile)
{
    return Words(tile, 3);
}

uint32_t CheckInside(Fake *, const uint32_t *a)
{
    Event("inside %s", TileWords(Arg<void>(a[0])).c_str());
    return Bit(gCheck.inside, gChecks.inside);
}
uint32_t CheckInsideCorners(Fake *, const uint32_t *a)
{
    Event("inside corners %s", TileWords(Arg<void>(a[0])).c_str());
    return Bit(gCheck.insideCorners, gChecks.insideCorners);
}
uint32_t CheckAboveGround(Fake *, const uint32_t *a)
{
    Event("above ground %s", TileWords(Arg<void>(a[0])).c_str());
    return Bit(gCheck.aboveGround, gChecks.aboveGround);
}
uint32_t CheckAwning(Fake *, const uint32_t *a)
{
    Event("awning %s", TileWords(Arg<void>(a[0])).c_str());
    return Bit(gCheck.awning, gChecks.awning) ? 3u : 0xffffffffu;
}
float CheckElevation(Fake *, const uint32_t *a)
{
    Event("elevation %s", TileWords(Arg<void>(a[0])).c_str());
    return gCheck.elevation[gChecks.elevation++ & 15];
}
float CheckWallHeight(Fake *, const uint32_t *)
{
    Event("wall height");
    return gCheck.wallHeight;
}
uint32_t CheckCurvedPools(Fake *, const uint32_t *)
{
    Event("curved pools");
    return Word(&gPools);
}
uint32_t PoolFind(Fake *, const uint32_t *a)
{
    Event("pool find %08x %08x %s", a[0], a[1], OnStack(a[2]) ? "" : "!");
    if (!gCheck.poolFound) return 0;
    *Arg<int32_t>(a[2]) = gCheck.poolId;
    return 1;
}
uint32_t PoolGet(Fake *, const uint32_t *a)
{
    Event("pool get %d", int32_t(a[0]));
    gPool = {gCheck.poolId, {gCheck.poolTile[0], gCheck.poolTile[1], 0}, gCheck.poolDirection};
    return Word(&gPool);
}
uint32_t CheckKind(Fake *, const uint32_t *)
{
    Event("object kind");
    return uint32_t(gCheck.kind);
}
uint32_t CheckKind5(Fake *, const uint32_t *)
{
    Event("object kind 5");
    return gCheck.kind5;
}
uint32_t CheckPostTransform(Fake *, const uint32_t *)
{
    Event("object post-transform");
    return Bit(gCheck.postTransform, gChecks.post);
}
uint32_t CheckNotch(Fake *, const uint32_t *)
{
    Event("object notch");
    return uint32_t(gCheck.notch);
}
uint32_t CheckInfo(Fake *, const uint32_t *)
{
    Event("object info");
    return gCheck.hasInfo ? Word(&gInfo) : 0;
}
uint32_t GlobalsDefinitions(Fake *, const uint32_t *)
{
    Event("definitions");
    return gCheck.hasDefinitions ? Word(&gDefinitions) : 0;
}
template <int Index> uint32_t DefinitionAnswer(Fake *, const uint32_t *a)
{
    Event("definition query %d %s", Index, a[0] == Word(&gInfo) ? "info" : a[0] ? "?" : "null");
    return gCheck.definitionAnswer[Index];
}
uint32_t ServiceAllocate(Fake *, const uint32_t *a)
{
    Event("allocate %u", a[0]);
    return Word(std::malloc(a[0] ? a[0] : 1));
}
uint32_t ServiceFree(Fake *, const uint32_t *a)
{
    void *const block = Arg<void>(a[0]);
    Event("free %s", block == gFootprintBlock ? "footprint" : block == gEdgesBlock ? "edges" : block ? "other" : "null");
    if (block == gFootprintBlock) gFootprintBlock = nullptr;
    if (block == gEdgesBlock) gEdgesBlock = nullptr;
    std::free(block);
    return 0;
}

void SetUpCheckFakes()
{
    gWorld.Reset(1);
    gWorld.Set(38, 0, 0, &CheckCurvedPools);
    gWorld.Set(56, 1, 0, &CheckAboveGround);
    gWorld.Set(59, 1, 0, &CheckAwning);
    gWorld.SetFloatFn(62, 1, &CheckElevation);
    gWorld.Set(70, 1, 0, &CheckInsideCorners);
    gWorld.Set(71, 1, 0, &CheckInside);
    gWorld.SetFloatFn(95, 0, &CheckWallHeight);
    gPools.Reset(6);
    gPools.Set(10, 1, 0, &PoolGet);
    gPools.Set(14, 3, 0, &PoolFind);
    gCheckObject.Reset(10);
    gCheckObject.Set(43, 0, 0, &CheckNotch);
    gCheckObject.Set(61, 0, 0, &CheckInfo);
    gCheckObject.Set(98, 0, 0, &CheckKind);
    gCheckObject.Set(116, 0, 0, &CheckKind5);
    gCheckObject.Set(126, 0, 0, &CheckPostTransform);
    gInfo.Reset(11);
    gGlobals.Reset(14);
    gGlobals.Set(24, 0, 0, &GlobalsDefinitions);
    gDefinitions.Reset(15);
    gDefinitions.Set(43, 1, 0, &DefinitionAnswer<0>);
    gDefinitions.Set(49, 1, 0, &DefinitionAnswer<1>);
    gDefinitions.Set(51, 1, 0, &DefinitionAnswer<2>);
    gDefinitions.Set(50, 1, 0, &DefinitionAnswer<3>);
    gService.Reset(16);
    gService.Set(3, 1, 0, &ServiceAllocate);
    gService.Set(4, 1, 0, &ServiceFree);
    worldfx::gLogging = false;
    worldfx::gLog.clear();
}

ifaces::cTSObject *CheckObject()
{
    return reinterpret_cast<ifaces::cTSObject *>(&gCheckObject);
}

bool __cdecl StandStructureOrRoof(const WorldTile *tile, ifaces::cTSObject *subject)
{
    Event("structure or roof %s%02x %s", TileWords(tile).c_str(), uint8_t(tile->segments), subject ? "object" : "null");
    return Bit(gCheck.structure, gChecks.structure);
}
bool __cdecl StandDeckFoundation(const worldmath::TileQuadrant *quadrant)
{
    Event("deck foundation %s%02x", TileWords(quadrant).c_str(), quadrant->quadrant);
    return Bit(gCheck.deck, gChecks.deck);
}
bool __cdecl StandCeilingTooLow(const WorldTile *tile, bool requireFloorAbove)
{
    Event("ceiling too low %s%02x %d", TileWords(tile).c_str(), uint8_t(tile->segments), requireFloorAbove);
    return Bit(gCheck.ceilingLow, gChecks.ceilingLow);
}
bool __cdecl StandCornerRaised(const WorldTile *tile)
{
    Event("corner raised %s", TileWords(tile).c_str());
    return Bit(gCheck.cornerRaised, gChecks.cornerRaised);
}
bool __cdecl StandEdges(const WorldTile *tile, nTSWorld::cIWorldDB *world, worldlot::LayerVertexVector *out)
{
    auto *const words = static_cast<nTSWorld::LayerVertex **>(static_cast<void *>(out));
    Event("edges %s%s %s", TileWords(tile).c_str(), world == reinterpret_cast<void *>(&gWorld) ? "world" : "?",
          words[0] || words[1] || words[2] ? "filled" : "empty");
    const int n = gCheck.edgeCount[gChecks.edges++ & 3];
    if (n) {
        auto *const block = static_cast<nTSWorld::LayerVertex *>(std::malloc(sizeof(nTSWorld::LayerVertex) * n));
        for (int i = 0; i < n; ++i) block[i] = {gCheck.edges[i][0], gCheck.edges[i][1], tile->level};
        gEdgesBlock = block;
        words[0] = block;
        words[1] = words[2] = block + n;
    }
    return gCheck.edgeAnswer;
}
void __cdecl StandFootprint(cTSObject *object, const float *position, const uint32_t *notch, FootprintCache *cache)
{
    Event("footprint %s %s%d %s", reinterpret_cast<void *>(object) == &gCheckObject ? "object" : "?",
          Words(position, 3).c_str(), int32_t(*notch), cache->mBegin || cache->mEnd ? "filled" : "empty");
    if (gCheck.rectCount) {
        auto *const block = static_cast<Rect *>(std::malloc(sizeof(Rect) * gCheck.rectCount));
        for (int i = 0; i < gCheck.rectCount; ++i) block[i] = gCheck.rects[i];
        gFootprintBlock = block;
        cache->mBegin = &block[0].x1;
        cache->mEnd = cache->mCapacity = &block[gCheck.rectCount].x1;
    }
    cache->mMinX = gCheck.bounds.x1;
    cache->mMinY = gCheck.bounds.y1;
    cache->mMaxX = gCheck.bounds.x2;
    cache->mMaxY = gCheck.bounds.y2;
}

struct CheckStandIns {
    shape::StandIn structure{0x7e0980, &worldstructure::StructureOrRoofAt, &StandStructureOrRoof};
    shape::StandIn deck{0x7e0380, &worldheights::IsDeckFoundationTile, &StandDeckFoundation};
    shape::StandIn ceiling{0x7de700, &worldlot::IsTileCeilingTooLow, &StandCeilingTooLow};
    shape::StandIn corner{0x7e2400, &worldheights::AnyCornerAboveGround, &StandCornerRaised};
    shape::StandIn edges{0x7f29a0, &worldlot::TileEdgeQuery, &StandEdges};
    shape::StandIn footprint{0x7eaf50, &cTSObjectFootprintAdapters::BuildFootprint, &StandFootprint};
};

// The globals the checks read through cells: the world DB, TS globals and the allocator service.
struct CheckScope {
    worldfx::Scope scope;
    CheckStandIns standIns;
    CheckScope()
    {
        scope.Set(worldfx::kWorldDbCell, &gWorld);
        scope.Set(worldfx::kAppCell, &gGlobals);
        scope.Set(0x10c95d4, &gService);
        scope.SetWord(0x10c95d8, 0x80000000u);
    }
};

CheckConfig RandomCheckConfig(Rng &rng)
{
    CheckConfig c{};
    c.wallHeight = rng.Chance(50) ? 3.0f : rng.Quarter(1, 16);
    c.inside = rng.Chance(20) ? 0 : rng.Next() | (rng.Next() << 24);
    c.insideCorners = rng.Chance(15) ? ~0u : rng.Next() | (rng.Next() << 24);
    c.aboveGround = rng.Chance(40) ? ~0u : rng.Next() | (rng.Next() << 24);
    c.awning = rng.Chance(30) ? 0 : rng.Next() | (rng.Next() << 24);
    // Elevation pairs whose gap sits on either side of the wall height, often within a few float steps of it.
    for (int i = 0; i < 16; i += 2) {
        const float low = rng.Quarter(-2, 16) + float(rng.Below(1000)) / 997.0f;
        float gap = c.wallHeight + 0.001f;
        if (rng.Chance(30)) gap = rng.Quarter(0, 24);
        for (uint32_t step = rng.Below(5); step; --step) gap = std::nextafter(gap, rng.Chance(50) ? 100.0f : -100.0f);
        c.elevation[i] = low;
        c.elevation[i + 1] = low + gap;
    }
    c.structure = rng.Chance(20) ? 0 : rng.Next() | (rng.Next() << 24);
    c.deck = rng.Next() | (rng.Next() << 24);
    c.ceilingLow = rng.Next() | (rng.Next() << 24);
    c.cornerRaised = rng.Chance(50) ? rng.Next() & rng.Next() : rng.Next() | (rng.Next() << 24);
    const int32_t kKinds[] = {10, 10, 5, 2, 0, 1, 9, 11};
    c.kind = kKinds[rng.Below(8)];
    c.notch = int32_t(rng.Below(8));
    c.kind5 = rng.Chance(40);
    c.hasInfo = rng.Chance(80);
    c.hasDefinitions = rng.Chance(80);
    c.postTransform = rng.Chance(60) ? 0 : rng.Next();
    for (uint8_t &answer : c.definitionAnswer) answer = rng.Chance(20) ? uint8_t(1 + rng.Below(255)) : 0;
    c.poolFound = rng.Chance(70);
    c.poolId = int32_t(rng.Below(50));
    c.poolTile[0] = int32_t(rng.Below(8));
    c.poolTile[1] = int32_t(rng.Below(8));
    c.poolDirection = rng.Chance(90) ? rng.Below(4) * 2 : rng.Below(8);
    // A footprint of 1-4 rectangles around (2..6, 2..6); the extent usually their union, sometimes empty.
    c.rectCount = int(rng.Below(5));
    c.bounds = {100.0f, 100.0f, -100.0f, -100.0f};
    for (int i = 0; i < c.rectCount; ++i) {
        Rect &r = c.rects[i];
        r.x1 = rng.Quarter(2, 16);
        r.y1 = rng.Quarter(2, 16);
        r.x2 = r.x1 + (rng.Chance(10) ? -0.25f : rng.Quarter(0, 8));
        r.y2 = r.y1 + (rng.Chance(10) ? -0.25f : rng.Quarter(0, 8));
        c.bounds = {(std::min)(c.bounds.x1, r.x1), (std::min)(c.bounds.y1, r.y1), (std::max)(c.bounds.x2, r.x2),
                    (std::max)(c.bounds.y2, r.y2)};
    }
    if (!c.rectCount) {
        constexpr float kFloatMax = 3.402823466e+38f;
        c.bounds = rng.Chance(40) ? Rect{kFloatMax, kFloatMax, -kFloatMax, -kFloatMax} : RandomRect(rng);
    } else if (rng.Chance(10)) {
        c.bounds = RandomRect(rng);
    }
    // Edge points on, just inside and just outside the 0.02 reach of a rectangle's sides and corners.
    const float kOffsets[] = {0.0f, 0.01f, 0.0199f, 0.02f, 0.0201f, 0.03f, 0.014f, 0.015f};
    for (auto &edge : c.edges) {
        const Rect &r = c.rectCount ? c.rects[rng.Below(uint32_t(c.rectCount))] : c.bounds;
        const float dx = kOffsets[rng.Below(8)] * (rng.Chance(50) ? 1.0f : -1.0f);
        const float dy = kOffsets[rng.Below(8)] * (rng.Chance(50) ? 1.0f : -1.0f);
        switch (rng.Below(4)) {
        case 0: edge[0] = r.x1 + dx, edge[1] = r.y1 + dy; break;
        case 1: edge[0] = r.x2 + dx, edge[1] = r.y2 + dy; break;
        case 2: edge[0] = (r.x1 + r.x2) * 0.5f + dx, edge[1] = r.y2 + dy; break;
        default: edge[0] = rng.Quarter(0, 40), edge[1] = rng.Quarter(0, 40); break;
        }
    }
    for (int &count : c.edgeCount) count = rng.Chance(40) ? 0 : int(1 + rng.Below(6));
    c.edgeAnswer = rng.Chance(50);
    return c;
}

template <class Call> void CompareChecks(difftest::Context &ctx, uint32_t trial, const CheckConfig &config, Call call)
{
    uint32_t results[2];
    std::vector<std::string> events[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        SetUpCheckFakes();
        gCheck = config;
        gChecks = {};
        gEvents.clear();
        gFootprintBlock = gEdgesBlock = nullptr;
        results[side] = call(side == 1);
        events[side] = gEvents;
    }
    ++ctx.cases;
    if (results[0] != results[1]) ctx.Fail("trial %u: result %u vs %u", trial, results[0], results[1]);
    if (events[0] != events[1])
        ctx.Fail("trial %u: events differ %s", trial, FirstDifference(events[0], events[1]).c_str());
}

WorldTile RandomTile(Rng &rng)
{
    return {int32_t(rng.Below(12)) - 2, int32_t(rng.Below(12)) - 2, int32_t(rng.Below(4)), int8_t(rng.Below(16)), {}};
}

} // namespace placement_test

DIFF_TEST(WorldObjectPlacement_IsCeilingAboveWallHeight, 0x7de550)
{
    using Fn = bool(__cdecl *)(const WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7de550);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 2246822519u + 41u};
        const CheckConfig config = RandomCheckConfig(rng);
        const WorldTile tile = RandomTile(rng);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsCeilingAboveWallHeight(&tile) : original(&tile));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsWholeTileCeilingTooLow, 0x7de8c0)
{
    using Fn = bool(__cdecl *)(const int32_t *, bool);
    const Fn original = ctx.Original<Fn>(0x7de8c0);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 2000; ++trial) {
        Rng rng{trial * 3266489917u + 43u};
        const CheckConfig config = RandomCheckConfig(rng);
        const WorldTile tile = RandomTile(rng);
        const bool requireFloorAbove = rng.Chance(50);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsWholeTileCeilingTooLow(&tile.x, requireFloorAbove)
                                   : original(&tile.x, requireFloorAbove));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsWholeTileDeckFoundation, 0x7e0400)
{
    using Fn = bool(__cdecl *)(const int32_t *);
    const Fn original = ctx.Original<Fn>(0x7e0400);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 2000; ++trial) {
        Rng rng{trial * 668265263u + 47u};
        const CheckConfig config = RandomCheckConfig(rng);
        const WorldTile tile = RandomTile(rng);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsWholeTileDeckFoundation(&tile.x) : original(&tile.x));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsBesideRaisedTile, 0x7e11c0)
{
    using Fn = bool(__cdecl *)(const WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7e11c0);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 374761393u + 53u};
        const CheckConfig config = RandomCheckConfig(rng);
        const WorldTile tile = RandomTile(rng);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsBesideRaisedTile(&tile) : original(&tile));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_AllCornersAboveGround, 0x7e1330)
{
    using Fn = bool(__cdecl *)(const int32_t *);
    const Fn original = ctx.Original<Fn>(0x7e1330);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 3000; ++trial) {
        Rng rng{trial * 2654435761u + 59u};
        const CheckConfig config = RandomCheckConfig(rng);
        const WorldTile tile = RandomTile(rng);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::AllCornersAboveGround(&tile.x) : original(&tile.x));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsDeckFoundationInsideCurvedPool, 0x7e1da0)
{
    using Fn = bool(__cdecl *)(const nTSWorld::WorldPoint *);
    const Fn original = ctx.Original<Fn>(0x7e1da0);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 2246822519u + 61u};
        CheckConfig config = RandomCheckConfig(rng);
        // Points around the curve's centre at about the 1.85 reach, or anywhere on the small lot.
        nTSWorld::WorldPoint point;
        if (rng.Chance(70)) {
            const float angle = float(rng.Below(3600)) * 0.001745329f;
            const float reach = 1.85f + float(int32_t(rng.Below(41)) - 20) * 0.0005f;
            int32_t cx = config.poolTile[0], cy = config.poolTile[1];
            const int32_t kDx[] = {-1, 0, 1, 0, 1, 0, -1, 0}, kDy[] = {-1, 0, -1, 0, 1, 0, 1, 0};
            cx += kDx[config.poolDirection & 7], cy += kDy[config.poolDirection & 7];
            point = {float(cx) + reach * std::cos(angle), float(cy) + reach * std::sin(angle), -1};
        } else {
            point = {rng.Quarter(0, 40) + float(rng.Below(100)) / 401.0f, rng.Quarter(0, 40), -1};
        }
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsDeckFoundationInsideCurvedPool(&point) : original(&point));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsCeilingTooHighAt, 0x7e8ef0)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *);
    const Fn original = ctx.Original<Fn>(0x7e8ef0);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 3266489917u + 67u};
        const CheckConfig config = RandomCheckConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsCeilingTooHighAt(CheckObject(), position)
                                   : original(CheckObject(), position));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_IsCeilingTooLowAt, 0x7e8f50)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *);
    const Fn original = ctx.Original<Fn>(0x7e8f50);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 4000; ++trial) {
        Rng rng{trial * 668265263u + 71u};
        const CheckConfig config = RandomCheckConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::IsCeilingTooLowAt(CheckObject(), position)
                                   : original(CheckObject(), position));
        });
    }
}

DIFF_TEST(WorldObjectPlacement_FootprintTouchesAwning, 0x7e9050)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *);
    const Fn original = ctx.Original<Fn>(0x7e9050);
    CheckScope scope;
    for (uint32_t trial = 0; trial < 6000; ++trial) {
        Rng rng{trial * 374761393u + 73u};
        const CheckConfig config = RandomCheckConfig(rng);
        float position[3];
        RandomPosition(rng, position);
        CompareChecks(ctx, trial, config, [&](bool isOurs) {
            return uint32_t(isOurs ? ObjectPlacement::FootprintTouchesAwning(CheckObject(), position)
                                   : original(CheckObject(), position));
        });
    }
}
