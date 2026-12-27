// Differential tests for the structures the object tool places along with an object
// (src/ts/cTSUserToolObjectPlacement.size.cpp) and for objecttool::CreateOwnedObject (src/ts/OwnedObjects.h).
//
// The flights of stairs, the floors and the walls themselves are stood in (they have tests of their own:
// tests/stairs_placement.cpp, ts_user_tool_object_surroundings.cpp, wall_placement.cpp) and log what they are asked for; the
// questions about the object and its parts run for real. The world: tests/user_tool_ground_fx.h.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x6804c1 narrowed: the active object is a multi-tile one, 0x67c6d9 calls through its tracker unchecked, and the tool has
//   its records: 0x680bd3 on use that of the stairs unchecked.
// 0x6801ae narrowed: the tool has its foundation record, 0x680277 calls on it unchecked, and the object's, whose children
//   0x78edc0 changes.
// 0x7979df narrowed: with a definition there is a table of objects, 0x797a4e calls on it unchecked.
#include "fuzz_helpers.h"
#include "user_tool_ground_fx.h"

#include "rz/StaticGetters.h"
#include "ts/OwnedObjects.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/StairsPlacement.h"
#include "world/WallPlacement.h"

#include <cstdint>
#include <cstring>

using namespace groundfx;
using nTSWorld::WorldPoint;
using ObjectPlacement::SnapState;
using wallplacement::RemovedKind;
using wallplacement::WallShape;
using worldmath::TileQuadrant;

namespace {

constexpr uint32_t kTrials = 4000;

struct Placing {
    int32_t stairs;   // how many the stairs' record has
    uint32_t visible; // bit (hash of the tile): its floor is
    bool noWorld;     // for the cached getter that the ship's first flight asks
};
Placing gPlacing;
int gFlightCount; // of a whole test

struct PlacingStands {
    static void *__cdecl World() { return gPlacing.noWorld ? nullptr : &W().worldDb; }
    static bool __cdecl PlaceFlight(uint32_t id, const TileQuadrant *top, bool wholeTiles, bool charged, const WorldPoint *end,
                                    cTSUserToolUndoableFloorElevation *heights, cTSUserToolUndoableModularStairs *stairs,
                                    SnapState *report)
    {
        if (report != &Tool()->mSnapState) Die("flight", "report");
        ++gFlightCount;
        Log("flight %#x from %d %d %d/%d to %s, %d %d, with %s and %s", id, top->x, top->y, top->level, top->quadrant,
            Words(end, 3).c_str(), wholeTiles, charged, Name(heights).c_str(), Name(stairs).c_str());
        gPlacing.stairs = (gPlacing.stairs + 3) % 4 - 1; // the next one may have none
        return false;
    }
    static void __fastcall SetFloorBetween(cTSUserToolObject *self, void *, float height, GroundCursorPos from,
                                           GroundCursorPos to, int32_t level, const WorldName *pattern, bool onFloor)
    {
        Log("%s floors %s from %s to %s on %d at %08x, %d", Name(self).c_str(), Text(*pattern), Words(&from, 3).c_str(),
            Words(&to, 3).c_str(), level, Bits(height), onFloor);
    }
    static bool __cdecl PlaceWalls(const LayerVertex *from, const LayerVertex *to, const uint32_t *wallId, WallShape shape,
                                   LayerVertex *end, cTSUserToolUndoableWall *walls, cTSUserToolUndoableFloorElevation *ground,
                                   cTSUserToolUndoableAwning *awnings, SnapState *report)
    {
        if (report != &Tool()->mSnapState) Die("walls", "report");
        Log("walls %u of shape %d from %s to %s with %s, %s and %s", *wallId, int32_t(shape), Words(from, 3).c_str(),
            Words(to, 3).c_str(), Name(walls).c_str(), Name(ground).c_str(), Name(awnings).c_str());
        *end = *to;
        return true;
    }
    static bool __cdecl RemoveWalls(const LayerVertex *from, const LayerVertex *to, RemovedKind kind, LayerVertex *end,
                                    cTSUserToolUndoableWall *walls, cTSUserToolUndoableAwning *awnings, SnapState *report,
                                    uint32_t tools)
    {
        if (report != &Tool()->mSnapState) Die("no walls", "report");
        Log("no walls of kind %d from %s to %s with %s and %s, tools %#x, full price %d", int32_t(kind), Words(from, 3).c_str(),
            Words(to, 3).c_str(), Name(walls).c_str(), Name(awnings).c_str(), tools, walls->mRefundsFullPrice);
        *end = *to;
        return true;
    }
};

struct PlacingTables {
    groundfx::GroundTables ground;
    Table database = ground.database, stairsRecord = T().record;

    PlacingTables()
    {
        database.On(49, [](Plain *, void *, const Tile *tile, uint8_t *visible) -> bool {
            if (visible) Die("floor visibility", "out");
            return Bit(gPlacing.visible, TileHash(tile) + uint32_t(tile->segments));
        });
        stairsRecord.On(28, [](FakeUndoable *, void *) -> int32_t { return gPlacing.stairs; });
    }
};

struct PlacingServices {
    GroundServices ground;
    shape::StandIn world{0x20e0b2, &::GetWorldDB, &PlacingStands::World};
    shape::StandIn placeFlight{0x795875, &stairsplacement::PlaceFlight, &PlacingStands::PlaceFlight};
    shape::StandIn setFloorBetween{0x67a5b9, &cTSUserToolObject::SetFloorBetween, &PlacingStands::SetFloorBetween};
    shape::StandIn placeWalls{0x793962, &wallplacement::PlaceWalls, &PlacingStands::PlaceWalls};
    shape::StandIn removeWalls{0x794d6c, &wallplacement::RemoveWalls, &PlacingStands::RemoveWalls};

    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        static PlacingTables tables;
        W().worldDb.vt = tables.database.Slots();
        for (int i = 6; i < kRecords; ++i) SetTable(W().record[i].bytes, tables.stairsRecord); // the stairs' and new ones
        gPlacing.stairs = int32_t(rng.Below(4)) - 1;
        gPlacing.visible = rng.Next() ^ (rng.Next() << 12);
        gPlacing.noWorld = rng.Chance(15);
    }
};

// A member of the tool, which has its records: `body(rng, call)`.
template <class Ours, class Body>
void ComparePlacing(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    PlacingServices services;
    Compare(ctx, rva, ours, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        GiveRecords(rng);
        Give(Tool()->mFoundationUndoable, 5);
        body(rng, call);
        LogChildren();
    });
}

GroundCursorPos AnyPosition(Rng &rng) { return {rng.Quarter(2, 32), rng.Quarter(2, 32), int32_t(rng.Below(3))}; }

// The walls of an object, or of none, in hand or not.
template <class Ours> void CompareFootprint(difftest::Context &ctx, uint32_t rva, Ours ours)
{
    ComparePlacing(ctx, rva, ours, 500, [](Rng &rng, auto call) {
        if (rng.Chance(10)) {
            for (int record = 0; record < 2; ++record) SetRecordObject(record, nullptr);
        }
        const GroundCursorPos position = AnyPosition(rng);
        call(Tool(), &position);
        Log("full price %d", reinterpret_cast<cTSUserToolUndoableWall *>(W().record[5].bytes)->mRefundsFullPrice);
    });
}

// The parts 0x6804c1 looks for.
constexpr uint32_t kPartGuids[] = {0x13269e9e, 0xb338fa36, 0x533e03cf, 0x5338faa5, 0x3338fa90, 0x7338fa2a,
                                   0xd338cfc0, 0xd3269e74, 0x93269e80, 0xd3269e84, 0xd338f8fa, 0x934e15c5,
                                   0xf34e15fb, 0xf338fa6f, 0xd3269e95, 0xd3269ed2};

} // namespace

// ==== walls ====

DIFF_TEST(ToolPlacement_PlaceFootprintRun, 0x681de2)
{
    CompareFootprint(ctx, 0x681de2, &cTSUserToolObject::PlaceFootprintRun);
}
DIFF_TEST(ToolPlacement_PlaceFootprintRoom, 0x6822de)
{
    CompareFootprint(ctx, 0x6822de, &cTSUserToolObject::PlaceFootprintRoom);
}
DIFF_TEST(ToolPlacement_RemoveFootprintWalls, 0x6801ae)
{
    CompareFootprint(ctx, 0x6801ae, &cTSUserToolObject::RemoveFootprintWalls);
}

// ==== the ship ====

DIFF_TEST(ToolPlacement_BuildStairsAndLandings, 0x6804c1)
{
    gFlightCount = 0;
    ComparePlacing(ctx, 0x6804c1, &cTSUserToolObject::BuildStairsAndLandings, 1500, [](Rng &rng, auto call) {
        // Most of its parts, or a few: all the objects there are, or some.
        FakeObject *const ship = &W().object[0];
        for (int record = 0; record < 2; ++record) SetRecordObject(record, rng.Chance(97) ? ship : nullptr);
        const uint32_t first = rng.Below(uint32_t(std::size(kPartGuids)));
        const int parts = rng.Chance(60) ? kObjects : 1 + int(rng.Below(kObjects));
        for (int i = 0; i < parts; ++i) {
            FakeObject &part = W().object[i];
            part.multiTile = true;
            part.trackerMissing = false;
            for (FakeObject *&held : part.held) held = nullptr; // nothing may hold a part of itself
            W().tracker[i].lead = &W().tracker[0];
            W().tracker[i].next = i + 1 < parts ? &W().tracker[i + 1] : nullptr;
            part.info = &W().info[i];
            W().info[i].dataId = kPartGuids[(first + uint32_t(i)) % std::size(kPartGuids)];
            // In sixteenths of a tile, as the simulator keeps them; now and then on the edge at 0.
            for (int32_t &at : part.fixed) at = rng.Chance(5) ? 0 : int32_t(rng.Below(8 * 16)) + 1;
        }
        ship->attribute[1] = uint16_t(rng.Chance(90) ? 2 * rng.Below(4) : 1 + 2 * rng.Below(5));
        const GroundCursorPos position = AnyPosition(rng);
        call(Tool(), &position);
    });
    fuzz::RequireOccurred(ctx, "a flight", uint64_t(gFlightCount), 2000);
}

// ==== objects for another ====

DIFF_TEST(ToolPlacement_CreateOwnedObject, 0x7979df)
{
    const Cell tree{0x10ded58, "tree of owners"};
    Compare(ctx, 0x7979df, &objecttool::CreateOwnedObject, 100, kTrials, [](Rng &rng, auto call) {
        W().noObjectTable = false;
        const uint32_t guid = rng.Chance(85) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid;
        ifaces::cTSObject *const owner = rng.Chance(90) ? &W().object[rng.Below(kObjects)] : nullptr;
        const WorldPoint position{rng.Quarter(0, 40), rng.Quarter(0, 40), int32_t(rng.Below(3))};
        call(guid, owner, &position);
    });
}
