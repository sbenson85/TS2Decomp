// Differential tests for the rules for laying floors and taking them away (src/world/FloorLayingRules.h).
//
// The world: tests/user_tool_ground_fx.h. Compared: the answer and the reports filed.
//
// Narrowings (docs/verification.md):
// 0x798a22 narrowed: the pools are there, 0x798bbe calls through them unchecked.
#include "user_tool_ground_fx.h"

#include "world/FloorLayingRules.h"

#include <cstdint>

using namespace groundfx;

namespace {

SnapState *StateOrNull(Rng &rng) { return rng.Chance(60) ? State() : nullptr; }
const cTSUserToolBuyBuild *ToolOrNull(Rng &rng) { return rng.Chance(75) ? Tool() : nullptr; }

} // namespace

DIFF_TEST(FloorLaying_CanLayFloor, 0x798a22)
{
    CompareGround(ctx, 0x798a22, &floorrules::CanLayFloor, 500, [](Rng &rng, auto call) {
        const Tile quarter = AnyQuarters(rng);
        // Now and then one corner of a room no higher than a wall.
        if (rng.Chance(20)) ElevationAt(quarter) = ElevationAt({quarter.x, quarter.y, quarter.level - 1}) + 2.75f;
        const bool onFloor = rng.Chance(50);
        SnapState *const state = StateOrNull(rng);
        Log("answer %d", call(&quarter, state, ToolOrNull(rng), onFloor));
    });
}
DIFF_TEST(FloorLaying_CanTakeFloor, 0x798f5f)
{
    CompareGround(ctx, 0x798f5f, &floorrules::CanTakeFloor, 100, [](Rng &rng, auto call) {
        const Tile tile = AnyQuarters(rng);
        SnapState *const state = StateOrNull(rng);
        Log("answer %d", call(&tile, state, ToolOrNull(rng)));
    });
}
