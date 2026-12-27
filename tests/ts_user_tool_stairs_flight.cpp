// Differential tests for where a flight of modular stairs reaches the ground (src/ts/cTSUserToolModularStairsFlight.h).
//
// The functions call each other for real on each side, in the world of tests/user_tool_stairs_fx.h: a lot whose ground slopes
// down, or whose upper storey ends at the top tile, with bumps, holes and places where nothing may be.
// Compared: the answer and the out arguments, the reports filed, what is asked of the rules for heights and neighbours in its
// order, the objects made to ask with, and the reference to the catalogue's product.
//
// Narrowings (docs/verification.md):
// 0x796a7c narrowed: the catalogue knows the stairs, whose product 0x796acd reads unchecked, and the top's quadrant is one side: no
//   caller has others, and the walk from tile to tile would never leave the first.
// 0x7952ba narrowed: the object table makes the object; 0x795360 asks it for its id unchecked.
#include "fuzz_helpers.h"
#include "user_tool_stairs_fx.h"

#include "ts/cTSUserToolModularStairsFlight.h"
#include "ts/cTSUserToolUndoableModularStairs.h"

#include <cstdint>
#include <cstdio>
#include <map>

using namespace flightfx;
using stairsplacement::TileCoord;
using worldmath::TileQuadrant;

namespace {

using Heights = cTSUserToolUndoableFloorElevation;
using Stairs = cTSUserToolUndoableModularStairs;

constexpr uint32_t kTrials = 6000;

Plain gHeights, gStairs;
Heights *PlaceRecords()
{
    static Table record = [] {
        Table table;
        table.On(8, [](Plain *self, void *) -> uint32_t {
            Log("%s commit", Name(self).c_str());
            return 0;
        });
        return table;
    }();
    Place(gHeights, record, "heights");
    Place(gStairs, record, "stairs");
    return reinterpret_cast<Heights *>(&gHeights);
}

// A lot with a tile to begin at, and a side to go down from there. Most let the flight arrive.
TileQuadrant PutLot(Rng &rng)
{
    const uint8_t side = AnySide(rng);
    const Direction ahead = DirectionOf(side);
    const auto place = [&rng](float along) { return int32_t(rng.Below(2)) + (along > 0 ? 1 : along < 0 ? 8 : 5); };
    TileQuadrant top{place(ahead.x), place(ahead.y), int32_t(rng.Below(3)), side};
    if (rng.Chance(4)) top.x = rng.Chance(50) ? 0 : kSpan - 2;
    if (rng.Chance(4)) top.y = rng.Chance(50) ? 0 : kSpan - 2;
    W().minLevel = top.level - int32_t(rng.Below(3));
    if (rng.Chance(2)) W().minLevel = top.level + 1;

    const bool slopes = rng.Chance(50);
    const bool storey = !slopes || rng.Chance(20);
    const float slope = rng.Chance(75) ? 0.75f : rng.Quarter(0, 6);
    const float edge = ahead.x + ahead.y > 0 ? 1.0f : 0.0f;
    const uint32_t holes = rng.Chance(60) ? 0 : rng.Below(25);
    for (int32_t x = 0; x < kSpan; ++x) {
        for (int32_t y = 0; y < kSpan; ++y) {
            const float corner = float(x - top.x) * ahead.x + float(y - top.y) * ahead.y - edge;
            if (slopes) CornerAt(x, y, top.level) -= (std::max)(corner, 0.0f) * slope;
            const bool past = float(x - top.x) * ahead.x + float(y - top.y) * ahead.y > 0.0f;
            if (storey && past) GroundOn(x, y, top.level) = rng.Chance(4);
            for (int32_t level = kLowest; level < kLowest + kLevels; ++level) {
                if (rng.Chance(holes)) GroundOn(x, y, level) = false;
            }
        }
    }
    // Bumps along the way, some of them below what counts.
    const uint32_t bumps = rng.Chance(40) ? 0 : 1 + rng.Below(8);
    static constexpr float kBumps[] = {0.0005f, -0.0005f, 0.002f, 0.1875f, -0.1875f, 0.09375f, 0.75f, -0.75f, 0.375f};
    for (uint32_t i = 0; i < bumps; ++i) {
        const int32_t tiles = int32_t(rng.Below(7)) - 1;
        const int32_t x = top.x + int32_t(ahead.x) * tiles + int32_t(rng.Below(2));
        const int32_t y = top.y + int32_t(ahead.y) * tiles + int32_t(rng.Below(2));
        CornerAt(x, y, top.level - int32_t(rng.Below(2))) += rng.Pick(kBumps);
    }
    return top;
}

// Not kGroundNotLevel (0x70): the first tile leaves another fault, and only the first is kept.
void RequireFaults(difftest::Context &ctx, std::map<int32_t, int> &faults)
{
    for (const int32_t fault : {0x1c, 0x1d, 0x6d, 0x6f, 0x71, 0x72, 0x75, 0x77, 0x78, 0x79}) {
        char label[40];
        std::snprintf(label, sizeof(label), "fault %#x", fault);
        fuzz::RequireOccurred(ctx, label, uint64_t(faults[fault]), 4);
    }
}

} // namespace

DIFF_TEST(StairsFlight_FindEnd, 0x796a7c)
{
    FlightServices services;
    uint64_t found = 0;
    std::map<int32_t, int> faults; // by code
    Compare(ctx, 0x796a7c, &stairsplacement::FindFlightEnd, 2500, fuzz::SeedCount(kTrials), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        services.Reset(rng);
        const FlatGround flat;
        Heights *const heights = PlaceRecords();
        const TileQuadrant top = PutLot(rng);
        WorldPoint end{-1.0f, -1.0f, 0};
        SnapState *const report = rng.Chance(85) ? State() : nullptr;
        const bool ends = call(kStairsId, top, rng.Chance(85) ? &end : nullptr, heights, report);
        Log("ends %d at %s", ends, Words(&end, 3).c_str());
        if (ends && end.x >= 0.0f) ++found;
        for (const auto &fault : State()->Reports()) ++faults[fault.Code()];
    });
    fuzz::RequireOccurred(ctx, "a flight that ends somewhere", found, 1000);
    RequireFaults(ctx, faults);
}

DIFF_TEST(StairsFlight_PlaceToGround, 0x7969ea)
{
    static bool may;
    struct Placing {
        static bool __cdecl PlaceFlight(uint32_t stairsId, const TileQuadrant *top, bool wholeTiles, bool charged,
                                        const WorldPoint *end, Heights *heights, Stairs *stairs, SnapState *report)
        {
            Log("flight %u from %s to %s: %d %d, %s %s %s", stairsId, Words(top, 3).c_str(), Words(end, 3).c_str(), wholeTiles,
                charged, Name(heights).c_str(), Name(stairs).c_str(), StateNameOf(report));
            return may;
        }
        static const char *StateNameOf(const SnapState *state) { return !state ? "none" : state == State() ? "state" : "?"; }
    };
    FlightServices services;
    const shape::StandIn placeFlight{0x795875, &stairsplacement::PlaceFlight, &Placing::PlaceFlight};
    uint64_t placed = 0;
    Compare(ctx, 0x7969ea, &stairsplacement::PlaceFlightToGround, 1000, fuzz::SeedCount(3000), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        services.Reset(rng);
        const FlatGround flat;
        Heights *const heights = PlaceRecords();
        may = rng.Chance(70);
        const TileQuadrant top = PutLot(rng);
        WorldPoint end{3.0f, 4.0f, 1};
        WorldPoint *const place = rng.Chance(75) ? &end : nullptr;
        const bool charged = rng.Chance(50);
        Stairs *const stairs = rng.Chance(60) ? reinterpret_cast<Stairs *>(&gStairs) : nullptr;
        const bool stands = call(kStairsId, &top, charged, place, heights, stairs, rng.Chance(85) ? State() : nullptr);
        Log("stands %d, %s", stands, Words(&end, 3).c_str());
        placed += stands;
    });
    fuzz::RequireOccurred(ctx, "a flight stood", placed, 300);
}

DIFF_TEST(StairsFlight_IsPieceBlocked, 0x7952ba)
{
    FlightServices services;
    uint64_t answers[2] = {};
    Compare(ctx, 0x7952ba, &stairsplacement::IsPieceBlocked, 500, 2000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        gFlight.noRoom = rng.Next() ^ (rng.Next() << 12);
        const Cell simSystem{0x10cc290, rng.Chance(80) ? &W().simSystem : nullptr};
        const uint32_t guid = rng.Chance(85) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid;
        const TileCoord tile{int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(3))};
        const int32_t facing = 2 * int32_t(rng.Below(4));
        const bool blocked = call(guid, &tile, &facing);
        ++answers[blocked];
        Log("blocked %d", blocked);
    });
    fuzz::RequireOccurred(ctx, "a blocked piece", answers[1], 300);
    fuzz::RequireOccurred(ctx, "a free one", answers[0], 300);
}

DIFF_TEST(StairsFlight_IsWallInFront, 0x7953b5)
{
    FlightServices services;
    uint64_t answers[2] = {};
    Compare(ctx, 0x7953b5, &stairsplacement::IsWallInFront, 2, 3000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const uint32_t walls = rng.Next() ^ (rng.Next() << 12);
        F().walls = walls & (rng.Next() ^ (rng.Next() << 12));
        const TileCoord tile{int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(3))};
        const int32_t facing = 2 * int32_t(rng.Below(4));
        const bool wall = call(&tile, &facing);
        ++answers[wall];
        Log("wall %d", wall);
    });
    fuzz::RequireOccurred(ctx, "a wall", answers[1], 500);
    fuzz::RequireOccurred(ctx, "none", answers[0], 500);
}

DIFF_TEST(StairsFlight_IsTooNearNeighbours, 0x7e9ab0)
{
    FlightServices services;
    Compare(ctx, 0x7e9ab0, &stairsplacement::IsTooNearNeighbours, 500, 1000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        gFlight.noRoom = rng.Next() ^ (rng.Next() << 12);
        const float position[] = {rng.Quarter(0, 40), rng.Quarter(0, 40), FromBits(int32_t(rng.Below(3)))};
        const int32_t facing = int32_t(rng.Below(8));
        Log("too near %d", call(&W().object[rng.Below(kObjects)], position, &facing, rng.Quarter(0, 9), rng.Quarter(0, 9)));
    });
}
