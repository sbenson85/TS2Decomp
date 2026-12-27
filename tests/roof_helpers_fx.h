#pragma once
// A lot with roofs and walls for the roof helpers' tests (tests/roof_helpers.cpp; src/world/RoofHelpers.h, lane 261226c).
//
// The lot remembers what is built and taken down; its other answers come from a hash of the question, flags that should be
// constant included, so a wrong question gets another answer. Only what changes something, or leaves the function, is written
// down (Note) and compared.
//
// Narrowed to what the game has: finite coordinates on whole and half tiles, a few levels, ids of roofs that are there.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "world_pagoda_settings.h" // the diagonal half pagoda's constructor reads its eaves there

#include "rz/StaticGetters.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/RoofHelpers.h"
#include "world/WallPlacementRules.h"
#include "world/WorldService.h"
#include "world/cWorldRoof.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {
namespace rooffx {

using namespace roofplacement;
using nTSWorld::tRoofObject;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;
using Rng = std::mt19937;

std::vector<std::string> gNotes;
void Note(const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gNotes.emplace_back(text);
}

bool Percent(Rng &rng, uint32_t percent) { return rng() % 100 < percent; }

// ---- the lot ----

constexpr int32_t kFirstRoofId = 40;

struct Lot {
    uint32_t salt;
    uint32_t wallPercent, plainPercent;     // of the places that hold a wall, and of the walls that are not a roof's
    uint32_t refusedPercent, keptPercent;   // of the walls that may not be put up, or taken down
    uint32_t coveredPercent;                // of the points with a roof over them
    uint32_t outsidePercent, lockedPercent; // of the tiles
    std::map<WallSegment, uint32_t, nTSWorld::WallSegmentLess> changed; // the wall's id there now, 0 for none
    std::vector<tRoofObject> roofs;
    std::vector<bool> isRemoved;
    uint32_t removals; // the heights change with each
};
Lot gLot;

uint32_t Hash(uint32_t salt, std::initializer_list<uint32_t> words)
{
    uint32_t hash = gLot.salt ^ salt * 0x9e3779b1u;
    for (const uint32_t word : words) {
        hash = (hash ^ word) * 0x01000193u;
        hash ^= hash >> 15;
    }
    return hash * 0x85ebca6bu >> 8;
}
uint32_t HashOf(uint32_t salt, const WallSegment &wall, uint32_t more = 0)
{
    return Hash(salt, {Bits(wall.from.x), Bits(wall.from.y), uint32_t(wall.from.level), Bits(wall.to.x), Bits(wall.to.y),
                       uint32_t(wall.to.level), more});
}
uint32_t WallIdAt(const WallSegment &wall)
{
    const auto changed = gLot.changed.find(wall);
    if (changed != gLot.changed.end()) return changed->second;
    if (HashOf(1, wall) % 100 >= gLot.wallPercent) return 0;
    return HashOf(2, wall) % 100 < gLot.plainPercent ? 1 + HashOf(3, wall) % 2 : kRoofWallId;
}
void NoteWall(const char *what, const WallSegment &wall)
{
    Note("%s (%g %g %d)-(%g %g %d)", what, wall.from.x, wall.from.y, wall.from.level, wall.to.x, wall.to.y, wall.to.level);
}
// The first two are as good as equal, the others are not.
float HeightOf(uint32_t hash)
{
    static const float kHeights[] = {2.0f, FromBits(Bits(2.0f) + 20), FromBits(Bits(2.0f) + 60), 3.5f};
    return kHeights[hash % 4];
}
tRoofObject *RoofById(int32_t id)
{
    const size_t index = size_t(id - kFirstRoofId);
    if (index < gLot.roofs.size() && !gLot.isRemoved[index]) return &gLot.roofs[index];
    std::fprintf(stderr, "roof_helpers_fx: roof %d is not on the lot\n", id);
    std::abort();
}

struct Fake {
    void *const *vtable;
};
Fake gWorld, gPartitions, gRoofs, gRoofRecord, gRemovedWalls, gBuiltWalls;

const char *NameOf(const void *record)
{
    return record == &gRemovedWalls ? "removed walls" : record == &gBuiltWalls ? "built walls" : "UNKNOWN RECORD";
}
cTSUserToolUndoableRoof *RoofRecord() { return reinterpret_cast<cTSUserToolUndoableRoof *>(&gRoofRecord); }
cTSUserToolUndoableWall *RemovedWalls() { return reinterpret_cast<cTSUserToolUndoableWall *>(&gRemovedWalls); }
cTSUserToolUndoableWall *BuiltWalls() { return reinterpret_cast<cTSUserToolUndoableWall *>(&gBuiltWalls); }

struct Fakes {
    static uint32_t Bool(bool value, uint32_t hash) { return (hash << 8) | uint32_t(value); } // the upper bytes are junk

    static void *__fastcall GetRoofs(void *, void *) { return &gRoofs; }
    static void *__fastcall GetPartitions(void *, void *) { return &gPartitions; }
    static uint32_t TileHash(uint32_t salt, const WorldTile &tile)
    {
        return Hash(salt, {uint32_t(tile.x), uint32_t(tile.y), uint32_t(tile.level), uint8_t(tile.segments)});
    }
    static uint32_t __fastcall IsInside(void *, void *, const WorldTile *tile)
    {
        const uint32_t hash = TileHash(4, *tile);
        return Bool(hash % 100 >= gLot.outsidePercent, hash);
    }
    static uint32_t __fastcall IsLocked(void *, void *, const WorldTile *tile)
    {
        const uint32_t hash = TileHash(5, *tile);
        return Bool(hash % 100 < gLot.lockedPercent, hash);
    }

    static uint32_t __fastcall HasWallSegment(void *, void *, const WallSegment *wall)
    {
        return Bool(WallIdAt(*wall) != 0, HashOf(6, *wall));
    }
    static uint32_t __fastcall GetWallId(void *, void *, const WallSegment *wall) { return WallIdAt(*wall); }

    static uint32_t PointHash(uint32_t salt, const WorldPoint &point, bool flag)
    {
        return Hash(salt, {Bits(point.x), Bits(point.y), uint32_t(point.level), uint32_t(flag), gLot.removals});
    }
    static float __fastcall CeilingHeightAt(void *, void *, const WorldPoint *point, bool gableEndsOnly)
    {
        return HeightOf(PointHash(7, *point, gableEndsOnly));
    }
    static float __fastcall RoofHeightAt(void *, void *, int32_t id, float x, float y, int32_t level, bool interpolate)
    {
        return HeightOf(PointHash(100 + uint32_t(id), {x, y, level}, interpolate));
    }
    static uint32_t __fastcall HasRoofAt(void *, void *, const WorldPoint *point, bool includeEaves)
    {
        const uint32_t hash = PointHash(9, *point, includeEaves);
        return Bool(hash % 100 < gLot.coveredPercent, hash);
    }
    static tRoofObject *__fastcall GetRoof(void *, void *, int32_t id) { return RoofById(id); }
    static uint32_t __fastcall HasGableEnds(void *, void *, int32_t id)
    {
        const uint32_t hash = Hash(10, {uint32_t(RoofById(id)->mRoofId)});
        return Bool(hash % 8 != 0, hash);
    }

    // The undo records.
    static uint32_t __fastcall AddRoof(void *, void *, const nTSWorld::tRoofCorner *a, const nTSWorld::tRoofCorner *b,
                                       int32_t type, int32_t *outId, float pitch, uint32_t unidentified2c, uint32_t announced)
    {
        Note("adds roof (%g %g %u)-(%g %g %u), type %d, pitch %g, %x, announced %u", a->x, a->y, a->level, b->x, b->y,
             b->level, type, pitch, unidentified2c, announced & 0xff);
        *outId = int32_t(gLot.salt % 1000);
        return gLot.salt;
    }
    static uint32_t __fastcall RemoveRoof(void *, void *, int32_t id, uint32_t announced)
    {
        RoofById(id);
        gLot.isRemoved[size_t(id - kFirstRoofId)] = true;
        ++gLot.removals;
        Note("removes roof %d, announced %u", id, announced & 0xff);
        return gLot.salt;
    }
    static uint32_t __fastcall RemoveWall(void *self, void *, const WallSegment *wall, const SnapState *report)
    {
        NoteWall(NameOf(self), *wall);
        Note("  takes it down%s", report ? ", REPORTED" : "");
        gLot.changed[*wall] = 0;
        return HashOf(11, *wall);
    }
    static uint32_t __fastcall BuildWall(void *self, void *, const WallSegment *wall, const uint32_t *id)
    {
        NoteWall(NameOf(self), *wall);
        Note("  puts up a %u", *id);
        gLot.changed[*wall] = *id;
        return HashOf(12, *wall);
    }

    // The rules for walls. Each files why not.
    static void File(SnapState *report, int32_t code, const WallSegment &wall)
    {
        report->Add(ObjectPlacement::SnapErrorReport(code, {wall.from.x, wall.from.y, float(wall.from.level)}));
    }
    static uint32_t __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *id, SnapState *report)
    {
        if (!report->Reports().empty()) Note("the report has a fault already");
        const uint32_t hash = HashOf(13, *wall, *id * 8 + WallIdAt(*wall));
        const bool can = hash % 100 >= gLot.refusedPercent;
        if (!can) File(report, 0x34, *wall);
        return Bool(can, hash);
    }
    static uint32_t __cdecl CanRemoveWall(const WallSegment *wall, SnapState *report)
    {
        NoteWall("may go?", *wall);
        const uint32_t hash = HashOf(14, *wall);
        const bool can = hash % 100 >= gLot.keptPercent;
        if (!can) File(report, 0x35, *wall);
        return Bool(can, hash);
    }
    static nTSWorld::cIWorldDB *__cdecl World() { return reinterpret_cast<nTSWorld::cIWorldDB *>(&gWorld); }
};

struct Slots {
    void *slot[80] = {};
    Slots(std::initializer_list<std::pair<int, void *>> entries)
    {
        for (const auto &[index, code] : entries) slot[index] = code;
    }
};
const Slots kWorldSlots{
    {36, &Fakes::GetRoofs}, {39, &Fakes::GetPartitions}, {57, &Fakes::IsLocked}, {71, &Fakes::IsInside}};
const Slots kPartitionSlots{{44, &Fakes::HasWallSegment}, {50, &Fakes::GetWallId}};
const Slots kRoofSlots{{22, &Fakes::CeilingHeightAt}, {25, &Fakes::GetRoof}, {30, &Fakes::RoofHeightAt},
                       {31, &Fakes::HasRoofAt}, {36, &Fakes::HasGableEnds}};
const Slots kRoofRecordSlots{{25, &Fakes::AddRoof}, {26, &Fakes::RemoveRoof}};

struct Stands {
    PagodaScope settings; // with the allocator service
    shape::StandIn world{0x212e61, &worldsvc::GetWorldDB, &Fakes::World};
    shape::StandIn otherWorld{0x20e0b2, &::GetWorldDB, &Fakes::World};
    shape::StandIn canPlaceWall{0x79479e, &wallplacement::CanPlaceWall, &Fakes::CanPlaceWall};
    shape::StandIn canRemoveWall{0x7942c4, &wallplacement::CanRemoveWall, &Fakes::CanRemoveWall};
    shape::StandIn buildWall{0x6bb57b, &cTSUserToolUndoableWall::BuildWall, &Fakes::BuildWall};
    shape::StandIn removeWall{0x6bb975, &cTSUserToolUndoableWall::RemoveWall, &Fakes::RemoveWall};

    Stands()
    {
        gWorld.vtable = kWorldSlots.slot;
        gPartitions.vtable = kPartitionSlots.slot;
        gRoofs.vtable = kRoofSlots.slot;
        gRoofRecord.vtable = kRoofRecordSlots.slot;
    }
};

// ---- the draws ----

float DrawCoordinate(Rng &rng, bool onHalfTiles)
{
    return float(rng() % 9) + (onHalfTiles ? float(rng() % 2) * 0.5f : 0.0f);
}

tRoofObject DrawRoof(Rng &rng, int32_t id)
{
    const bool onHalfTiles = Percent(rng, 20);
    tRoofObject roof;
    roof.mRoofId = uint32_t(id);
    roof.mX0 = DrawCoordinate(rng, onHalfTiles);
    roof.mY0 = DrawCoordinate(rng, onHalfTiles);
    roof.mX1 = DrawCoordinate(rng, onHalfTiles);
    roof.mY1 = DrawCoordinate(rng, onHalfTiles);
    roof.mLevel = roof.mLevel1 = rng() % 3;
    roof.mType = 1 + int32_t(rng() % 22);
    roof.mHasEaves = uint8_t(rng() % 2);
    roof.mRidgeAlongX = uint8_t(rng() % 2);
    roof.mNoEavesX = uint8_t(rng() % 2);
    roof.mNoEavesY = uint8_t(rng() % 2);
    roof.mPitch = 0.5f;
    roof.mUnidentified2c = 0;
    roof.mEavesX = float(1 + rng() % 3) * 0.5f;
    roof.mEavesY = float(1 + rng() % 3) * 0.5f;
    return roof;
}

void DrawLot(Rng &rng)
{
    gLot = {};
    gLot.salt = rng();
    gLot.wallPercent = rng() % 5 * 25;
    gLot.plainPercent = rng() % 3 * 25;
    gLot.refusedPercent = rng() % 3 * 25;
    gLot.keptPercent = Percent(rng, 60) ? 0 : 5;
    gLot.coveredPercent = 50 + rng() % 3 * 25;
    gLot.outsidePercent = rng() % 3 * 10;
    gLot.lockedPercent = rng() % 3 * 10;
    const uint32_t count = 1 + rng() % 6;
    for (uint32_t i = 0; i < count; ++i) gLot.roofs.push_back(DrawRoof(rng, kFirstRoofId + int32_t(i)));
    gLot.isRemoved.assign(count, false);
    DrawPagodaWorld(rng);
    for (uint32_t &answer : gPagoda.answer) answer = Bits(float(1 + rng() % 8) * 0.25f);
}

int32_t AnyRoof(Rng &rng) { return kFirstRoofId + int32_t(rng() % gLot.roofs.size()); }

// The roofs in two lists; each is in one of them at most.
struct TwoLists {
    std::vector<int32_t> roofs, others;
    explicit TwoLists(Rng &rng)
    {
        for (const tRoofObject &roof : gLot.roofs) {
            const uint32_t where = rng() % 5;
            if (where < 2) roofs.push_back(int32_t(roof.mRoofId));
            else if (where < 4) others.push_back(int32_t(roof.mRoofId));
        }
    }
};

void NoteWalls(const RoofWallSet &walls)
{
    for (const WallSegment &wall : walls) NoteWall("found", wall);
}
void NoteReport(const SnapState &report)
{
    for (const auto &fault : report.Reports()) Note("fault %x at %g %g", fault.Code(), fault.Position().x, fault.Position().y);
}

// Runs `body(rng, function)` on the same lot with the original and with ours, and compares the notes.
template <class Ours, class Body>
void Compare(difftest::Context &ctx, uint32_t rva, Ours ours, uint32_t seeds, Body body)
{
    const Stands stands;
    const auto original = ctx.Original<Ours>(rva);
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        std::vector<std::string> notes[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed * 2654435761u + rva);
            DrawLot(rng);
            gNotes.clear();
            body(rng, side == 0 ? original : ours);
            notes[side] = gNotes;
        }
        ++ctx.cases;
        if (notes[0] == notes[1]) continue;
        size_t at = 0;
        while (at < notes[0].size() && at < notes[1].size() && notes[0][at] == notes[1][at]) ++at;
        const auto text = [&](int side) { return at < notes[side].size() ? notes[side][at].c_str() : "(the end)"; };
        return ctx.Fail("seed %u, note %zu: original \"%s\", ours \"%s\"", seed, at, text(0), text(1));
    }
}

} // namespace rooffx
} // namespace
