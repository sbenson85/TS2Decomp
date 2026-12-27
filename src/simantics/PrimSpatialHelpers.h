#pragma once
// Leaf spatial/placement helpers used by SimAntics primitives (PrimS2A, PrimT71, PrimS77) and
// nTSSG::cAnimatable::CarryOutTransfer. RVAs are 1.18.0.187.
#include "ifaces/cTSObject.h"
#include "world/SnapState.h"

#include <cstdint>

namespace primspatial {

// A 16.16 fixed-point 2D tile offset (8 bytes).
struct FixedOffset2D {
    int32_t mX;
    int32_t mY;

    // 0x45c160 (__thiscall, ret 4): fills (mX, mY) with a unit 16.16 tile step for direction & 7
    // (0: (-1,0), 1: (-1,1), 2: (0,1), 3: (1,1), 4: (1,0), 5: (1,-1), 6: (0,-1), 7: (-1,-1)).
    // Returns this.
    FixedOffset2D *FromDirection(int32_t direction);
};
static_assert(sizeof(FixedOffset2D) == 8, "FixedOffset2D layout");

struct SpatialChecks {
    // 0x5795f0 (__cdecl): rotates (*first, *second) by octant & 7 in 90-degree increments
    // (0: (a,b), 2: (-b,a), 4: (-a,-b), 6: (b,-a); odd octants set both to 0).
    static void __cdecl RotateOctantPair(int32_t octant, int32_t *first, int32_t *second);

    // 0x546af0 (__cdecl): queries wall edges on the tile given by three signed tile bytes through the
    // world DB partition manager (slot 39 -> WallOnCellEdge slot 43) for segment bits 2, 4, 8, 16, 32,
    // mapping 2->0x01, 4->0x04, 8->0x10, then rotates the 8-bit mask by direction % 8 when direction != 0.
    static uint32_t __cdecl GetTileWallMask(const uint8_t *tileBytes, int32_t direction);

    // 0x57ea20 (__cdecl): tests whether `object` matches the Prim77 message filter `kind`:
    //   0: GetOwnerId() == ownerId (signed 16-bit comparison)
    //   1: GetCategory() == category (signed 16-bit vs 32-bit comparison)
    //   3: room at tile centre != 0 (indoors)
    //   4: room at tile centre == 0 (outdoors)
    //   default: true.
    static bool __cdecl MatchesMessageFilter(ifaces::cTSObject *object, uint32_t kind, int16_t ownerId,
                                             int32_t category);

    // 0x7ebb10 (__cdecl): checks whether `object` may attach into `container`'s slot `slot` at `worldPos`,
    // appending findings to `state` when non-null (otherwise returning false on the first failure).
    static bool __cdecl CheckSlotAttachment(ifaces::cTSObject *object, const float *worldPos,
                                            ifaces::cTSObject *container, int32_t slot,
                                            ObjectPlacement::SnapState *state);

    // 0x7e8aa0 (__cdecl): checks whether `object` may snap into `container`'s slot `slot`, recording
    // multi-tile errors (interface 0x5a6216f6) and slot attachment findings into `state` when non-null.
    static bool __cdecl CanSnapIntoSlot(ifaces::cTSObject *object, ifaces::cTSObject *container, uint32_t slot,
                                        ObjectPlacement::SnapState *state);
};

} // namespace primspatial
