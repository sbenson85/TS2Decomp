#pragma once
// Whether a build or buy tool may lay a floor on a tile, or take one away. RVAs are 1.18.0.187; both __cdecl.
//
// With a report every fault is filed in it, on the ground where it is, and the checks go on; without one the first fault
// ends them.
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstdint>

class cTSUserToolBuyBuild;

namespace floorrules {

// The faults' codes, for the player's tooltip.
enum Fault : int32_t {
    kTileLocked = 0x51,       // outside the lot's inner part, one of the lot's fixed tiles, or not the apartment's to change
    kNothingToRestOn = 0x52,  // no wall or floor near it; or outside the apartment's rooms
    kTileNotFlat = 0x53,
    kObjectNeedsFloor = 0x54, // something stands on the floor to be taken
    kObjectInTheWay = 0x55,   // on the tile, or too high for the room below
    kOverDeckFoundation = 0x56,
    kBelowGround = 0x57,
    kOnRoad = 0xa5,
};

// 0x798a22: a floor may be laid on the quarter. `tool` (may be null) is the one that lays it: in an apartment it is kept to
// its rooms, of which the floor's own tile is asked when the floor is laid from above (`onFloor`), else the tile below.
bool __cdecl CanLayFloor(const nTSWorld::WorldTile *quarter, ObjectPlacement::SnapState *report,
                         const cTSUserToolBuyBuild *tool, bool onFloor);

// 0x798f5f: the tile's floor may be taken away.
bool __cdecl CanTakeFloor(const nTSWorld::WorldTile *tile, ObjectPlacement::SnapState *report,
                          const cTSUserToolBuyBuild *tool);

} // namespace floorrules
