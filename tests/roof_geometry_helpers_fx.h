#pragma once
// fakes: cIIndexedMeshBuilder, cITSGlobals, cITSCatalog, cITSProductRoof
// What the roof geometry's tests (tests/roof_geometry_helpers.cpp; src/world/RoofGeometryHelpers.h, lane 261226r) add to
// the lot of tests/roof_helpers_fx.h: a mesh builder that writes down what it is given, and for the auto roof tool a storey
// with rooms, floors and a catalog.
//
// Narrowed to what the game has: as in roof_helpers_fx.h; rooms are boxes of tiles inside the lot.
#include "roof_helpers_fx.h"
#include "sg_roof_triangles_fixture.h" // the face's virtual base

#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "world/FloorLayingRules.h"
#include "world/RoofGeometryHelpers.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <iterator>

namespace {
namespace geometryfx {

using namespace roofgeometry;
using namespace rooffx;
using nGZSceneGraph::cIIndexedMeshBuilder;
using worldmath::TileQuadrant;

// ---- the mesh ----

// A float as its bits. Every NaN is the same one, and so are the zeros: nothing downstream tells them apart.
uint32_t Word(float value) { return value != value ? 0x7fc00000u : value == 0.0f ? 0 : Bits(value); }

struct MeshFakes {
    static void __fastcall Reset(void *, void *, uint32_t keepGroups) { Note("reset %u", keepGroups & 0xff); }
    static void __fastcall Finish(void *, void *) { Note("finish"); }
    static void __fastcall AddPosition(void *, void *, const float *at)
    {
        Note("position %x %x %x", Word(at[0]), Word(at[1]), Word(at[2]));
    }
    static void __fastcall AddNormal(void *, void *, const float *to)
    {
        Note("normal %x %x %x", Word(to[0]), Word(to[1]), Word(to[2]));
    }
    static void __fastcall AddTexCoord(void *, void *, const float *uv, uint32_t set)
    {
        Note("texture %x %x, set %u", Word(uv[0]), Word(uv[1]), set);
    }
    static void __fastcall SetGroupName(void *, void *, const char *name) { Note("group %s", name); }
    static void __fastcall MarkUnknown(void *, void *) { Note("face"); }
    static void __fastcall CommitGroup(void *, void *) { Note("  done"); }
    static void __fastcall AddPositionIndex(void *, void *, uint32_t index) { Note("  position %u", index); }
    static void __fastcall AddNormalIndex(void *, void *, uint32_t index) { Note("  normal %u", index); }
    static void __fastcall AddTexCoordIndex(void *, void *, uint32_t index, uint32_t set)
    {
        Note("  texture %u, set %u", index, set);
    }
};

cIIndexedMeshBuilder *Mesh()
{
    roof_tri::InstallFace();
    const std::pair<int, void *> slots[] = {
        {0, &MeshFakes::Reset},         {1, &MeshFakes::Finish},       {9, &MeshFakes::AddPosition},
        {10, &MeshFakes::AddNormal},    {11, &MeshFakes::AddTexCoord}, {27, &MeshFakes::SetGroupName},
        {28, &MeshFakes::MarkUnknown},  {29, &MeshFakes::CommitGroup}, {35, &MeshFakes::AddPositionIndex},
        {36, &MeshFakes::AddNormalIndex}, {37, &MeshFakes::AddTexCoordIndex},
    };
    for (const auto &[slot, code] : slots) roof_tri::gFaceVT[slot] = code;
    return reinterpret_cast<cIIndexedMeshBuilder *>(&roof_tri::gFace);
}
// Every triangle has let go of the mesh again.
void NoteMeshReferences()
{
    Note("%d references", roof_tri::gFace.base.refs);
    roof_tri::gCalls.clear();
}

// The harness does not start the image's locale, which its own formatting asks for.
cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    char text[64];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    self->mString = text;
    return self;
}

// ---- the storey ----

struct Storey {
    int32_t width, height;
    float pitch;
    struct Room {
        int16_t id;
        std::vector<TileQuadrant> tiles;
    };
    std::vector<Room> rooms;
    uint32_t openPercent;    // of the quadrants of a room that are not in it after all, or that have a room or a floor on top
    uint32_t refusedPercent; // of the tiles that may not have a floor
    bool hasFlatRoof;
    const char *deckPattern;
};
Storey gStorey;
Fake gFloors;

struct StoreyFakes {
    static uint32_t __fastcall HasAnyFloor(void *, void *, const WorldTile *tile, uint32_t mask, uint32_t checkVisible)
    {
        const uint32_t hash = Hash(20, {Fakes::TileHash(21, *tile), mask & 0xff, checkVisible & 0xff});
        return Fakes::Bool(hash % 100 < gStorey.openPercent, hash);
    }
    static float __fastcall GetWidth(void *, void *) { return float(gStorey.width) + 0.75f; }
    static float __fastcall GetHeight(void *, void *) { return float(gStorey.height) + 0.75f; }

    static void __fastcall GetTiles(void *, void *, uint32_t room, nTSWorld::QuadrantList *tiles, int32_t kind)
    {
        for (const Storey::Room &each : gStorey.rooms) {
            if (each.id == int16_t(room) && kind == 1) tiles->assign(each.tiles.begin(), each.tiles.end());
        }
    }
    // A room above if the kind is 1, the one it is in if it is 0; the upper half of eax is junk.
    static uint32_t __fastcall GetRoomAtPosition(void *, void *, const float *at, int32_t kind, uint32_t exact)
    {
        const uint32_t hash = Hash(22, {Bits(at[0]), Bits(at[1]), Bits(at[2]), uint32_t(kind), exact & 0xff});
        const bool isUsual = hash % 100 >= gStorey.openPercent;
        return hash << 16 | uint32_t(isUsual == (kind == 0) ? 7 : 0);
    }
    static void __fastcall GetRoomsOnLevel(void *, void *, int32_t level, int32_t kind, nTSWorld::RoomIdSet *rooms)
    {
        Note("rooms on level %d, kind %d", level, kind);
        for (const Storey::Room &room : gStorey.rooms) rooms->insert(room.id);
    }

    static tRoofObject *__fastcall GetRoof(void *, void *, int32_t id)
    {
        const size_t index = size_t(id - kFirstRoofId);
        return index < gLot.roofs.size() ? &gLot.roofs[index] : nullptr;
    }
    static float __fastcall GetPitch(void *, void *) { return gStorey.pitch; }

    // The undo record puts the roof on the lot.
    static uint32_t __fastcall AddRoof(void *self, void *, const nTSWorld::tRoofCorner *a, const nTSWorld::tRoofCorner *b,
                                       int32_t type, int32_t *outId, float pitch, uint32_t unidentified2c, uint32_t announced)
    {
        int32_t ignored;
        Fakes::AddRoof(self, nullptr, a, b, type, &ignored, pitch, unidentified2c, announced);
        tRoofObject roof{};
        roof.mRoofId = uint32_t(*outId = kFirstRoofId + int32_t(gLot.roofs.size()));
        roof.mX0 = a->x, roof.mY0 = a->y, roof.mX1 = b->x, roof.mY1 = b->y;
        roof.mLevel = a->level, roof.mLevel1 = b->level;
        roof.mType = type;
        roof.mRidgeAlongX = uint8_t(Hash(23, {roof.mRoofId}) % 2);
        roof.mPitch = pitch;
        gLot.roofs.push_back(roof);
        gLot.isRemoved.push_back(false);
        return gLot.salt;
    }

    static uint32_t __cdecl CanLayFloor(const WorldTile *tile, const void *report, const void *tool, uint32_t onFloor)
    {
        const uint32_t hash = Hash(24, {Fakes::TileHash(25, *tile), uint32_t(report != nullptr), uint32_t(tool != nullptr),
                                        onFloor & 0xff});
        return Fakes::Bool(hash % 100 >= gStorey.refusedPercent, hash);
    }
    static void __fastcall LayFloor(void *self, void *, const WorldTile *tile, const nTSWorld::WorldName *pattern)
    {
        Note("%s: floor %d %d %d, quadrants %x, %s", self == &gFloors ? "floors" : "UNKNOWN RECORD", tile->x, tile->y,
             tile->level, uint8_t(tile->segments), pattern->text);
    }

    static void *__cdecl Globals();
    static void *__fastcall GetCatalog(void *, void *);
    static void *__fastcall FindRoof(void *, void *, uint32_t id);
    static const char *__fastcall GetRoofFloorPatternName(void *, void *) { return gStorey.deckPattern; }
};

struct LongSlots {
    void *slot[96] = {};
    LongSlots(const Slots &base, std::initializer_list<std::pair<int, void *>> entries)
    {
        std::copy(std::begin(base.slot), std::end(base.slot), slot);
        for (const auto &[index, code] : entries) slot[index] = code;
    }
};
const LongSlots kStoreyWorldSlots{
    kWorldSlots, {{51, &StoreyFakes::HasAnyFloor}, {79, &StoreyFakes::GetWidth}, {80, &StoreyFakes::GetHeight}}};
const LongSlots kStoreyPartitionSlots{kPartitionSlots,
                                      {{76, &StoreyFakes::GetTiles},
                                       {80, &StoreyFakes::GetRoomAtPosition},
                                       {82, &StoreyFakes::GetRoomsOnLevel}}};
const LongSlots kStoreyRoofSlots{kRoofSlots, {{25, &StoreyFakes::GetRoof}, {42, &StoreyFakes::GetPitch}}};
const LongSlots kStoreyRecordSlots{kRoofRecordSlots, {{25, &StoreyFakes::AddRoof}}};
const LongSlots kGlobalsSlots{Slots{}, {{16, &StoreyFakes::GetCatalog}}};
const LongSlots kCatalogSlots{Slots{}, {{64, &StoreyFakes::FindRoof}}};
const LongSlots kFlatRoofSlots{Slots{}, {{6, &StoreyFakes::GetRoofFloorPatternName}}};

Fake gGlobals{kGlobalsSlots.slot}, gCatalog{kCatalogSlots.slot}, gFlatRoof{kFlatRoofSlots.slot};

void *__cdecl StoreyFakes::Globals() { return &gGlobals; }
void *__fastcall StoreyFakes::GetCatalog(void *, void *) { return &gCatalog; }
void *__fastcall StoreyFakes::FindRoof(void *, void *, uint32_t id)
{
    return id == 5 && gStorey.hasFlatRoof ? &gFlatRoof : nullptr;
}
cTSUserToolUndoableFloorPattern *Floors() { return reinterpret_cast<cTSUserToolUndoableFloorPattern *>(&gFloors); }

struct StoreyStands {
    shape::StandIn sprintf{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn globals{0x20ddfb, &TSGlobals, &StoreyFakes::Globals};
    shape::StandIn canLayFloor{0x798a22, &floorrules::CanLayFloor, &StoreyFakes::CanLayFloor};
    shape::StandIn layFloor{0x6b7d2c, &cTSUserToolUndoableFloorPattern::LayFloor, &StoreyFakes::LayFloor};
    void *const cachedWorld = *GameAddress<void *>(worldsvc::kWorldDbCell);

    StoreyStands()
    {
        gWorld.vtable = kStoreyWorldSlots.slot;
        gPartitions.vtable = kStoreyPartitionSlots.slot;
        gRoofs.vtable = kStoreyRoofSlots.slot;
        gRoofRecord.vtable = kStoreyRecordSlots.slot;
        *GameAddress<void *>(worldsvc::kWorldDbCell) = &gWorld;
    }
    ~StoreyStands() { *GameAddress<void *>(worldsvc::kWorldDbCell) = cachedWorld; }
};

// A room is a box, with some of its quadrants missing.
Storey::Room DrawRoom(Rng &rng, int16_t id)
{
    Storey::Room room{id, {}};
    const int32_t x0 = int32_t(rng() % uint32_t(gStorey.width)), y0 = int32_t(rng() % uint32_t(gStorey.height));
    const int32_t x1 = std::min<int32_t>(gStorey.width, x0 + 1 + int32_t(rng() % 9));
    const int32_t y1 = std::min<int32_t>(gStorey.height, y0 + 1 + int32_t(rng() % 9));
    const uint32_t partPercent = rng() % 3 * 10;
    for (int32_t x = x0; x < x1; ++x) {
        for (int32_t y = y0; y < y1; ++y) room.tiles.push_back({x, y, 1, uint8_t(Percent(rng, partPercent) ? rng() % 16 : 15)});
    }
    return room;
}

void DrawStorey(Rng &rng)
{
    gStorey = {};
    gStorey.width = 1 + int32_t(rng() % 14);
    gStorey.height = 1 + int32_t(rng() % 14);
    gStorey.pitch = float(1 + rng() % 8) * 0.25f;
    gStorey.openPercent = rng() % 3 * 2;
    gStorey.refusedPercent = rng() % 3 * 25;
    gStorey.hasFlatRoof = Percent(rng, 70);
    gStorey.deckPattern = Percent(rng, 70) ? "floor_test" : nullptr;
    const uint32_t count = rng() % 5;
    for (uint32_t i = 0; i < count; ++i) gStorey.rooms.push_back(DrawRoom(rng, int16_t(int32_t(i * 3) - 2)));
    if (Percent(rng, 70)) gLot.coveredPercent = 0;
}

// rooffx::Compare with a storey, and the random numbers from the same place.
template <class Function, class Body>
void CompareGeometry(difftest::Context &ctx, uint32_t rva, Function ours, uint32_t seeds, Body body)
{
    Compare(ctx, rva, ours, seeds, [&](Rng &rng, Function function) {
        const StoreyStands stands;
        DrawStorey(rng);
        auto *const random = GameAddress<cRZRandom>(0x10deeb0);
        const cRZRandom before = *random;
        *random = {rng(), 0, 0};
        body(rng, function);
        Note("random state %x", random->mIntegerSeed);
        *random = before;
    });
}

// ---- the plan ----

// The members of a cAutoRoofPlan, which are its own business (src/world/RoofGeometryHelpers.h).
struct PlanMembers {
    std::vector<int8_t> tiles;
    int32_t scanColumn, scanRow, width, height, minX, minY, maxX, maxY;
    TileRectSet finished, open;
};
static_assert(sizeof(PlanMembers) == sizeof(cAutoRoofPlan), "PlanMembers layout");

PlanMembers &MembersOf(cAutoRoofPlan &plan) { return reinterpret_cast<PlanMembers &>(plan); }

void NoteRects(const char *what, const TileRectSet &rects)
{
    for (const TileRect &rect : rects)
        Note("%s %d %d - %d %d, row %d", what, rect.x0, rect.y0, rect.x1, rect.y1, rect.lastRow);
}
void NotePlan(cAutoRoofPlan &plan)
{
    const PlanMembers &members = MembersOf(plan);
    Note("plan %d by %d, scan %d %d, box %d %d - %d %d", members.width, members.height, members.scanColumn, members.scanRow,
         members.minX, members.minY, members.maxX, members.maxY);
    for (size_t i = 0; i < members.tiles.size(); ++i) {
        if (members.tiles[i]) Note("tile %zu: %d", i, members.tiles[i]);
    }
    NoteRects("finished", members.finished);
    NoteRects("open", members.open);
}

// Boxes of marked tiles, which overlap and touch, and single ones.
void MarkSome(Rng &rng, cAutoRoofPlan &plan)
{
    const auto width = uint32_t(MembersOf(plan).width), height = uint32_t(MembersOf(plan).height);
    for (uint32_t boxes = rng() % 6; boxes > 0; --boxes) {
        const uint32_t x0 = rng() % width, y0 = rng() % height;
        const uint32_t x1 = std::min<uint32_t>(width, x0 + 1 + rng() % 9), y1 = std::min<uint32_t>(height, y0 + 1 + rng() % 9);
        for (uint32_t y = y0; y < y1; ++y) {
            for (uint32_t x = x0; x < x1; ++x) plan.Mark(int32_t(x), int32_t(y), int8_t(1 << rng() % 4));
        }
    }
}

cAutoRoofPlan DrawPlan(Rng &rng)
{
    cAutoRoofPlan plan(1 + int32_t(rng() % 14), 1 + int32_t(rng() % 14));
    MarkSome(rng, plan);
    return plan;
}

} // namespace geometryfx
} // namespace
