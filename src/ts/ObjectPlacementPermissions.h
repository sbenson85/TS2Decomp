#pragma once
// What the player may do with an object in the buy and build modes: pick it up, put it somewhere, sell it. Free functions
// (__cdecl, RVAs 1.18.0.187), built for size except IsInListedRoom and CanPutInSlot.
//
// Where a `state` is taken it may be null: with one every reason against is filed in it and the checks go on; without
// one the first reason ends them.
#include <cstdint>
#include <vector>

class cTSUserToolUndoableModularStairs;
namespace ifaces {
class cTSObject;
} // namespace ifaces
namespace ObjectPlacement {
class SnapState;
}

namespace placementrules {

// The snap error codes the checks file.
enum Refusal : int32_t {
    kCannotMove = 0x24,
    kCannotDelete = 0x26,
    kInUse = 0x27,
    kHasContents = 0x38,
    kHoldsPerson = 0x39,
    kContentsInUse = 0x3a,
    kInListedRoom = 0xa7,
};

// ---- about the object ----

// 0x797df7: someone is using it (attribute 0x3e counts them, or attribute 8 bit 5), or one of its parts.
bool __cdecl IsInUse(ifaces::cTSObject *target);
// 0x797ab7: something standing in its slots, or in a part's, is in use.
bool __cdecl AreContentsInUse(ifaces::cTSObject *holder);
// 0x797be3: a person is in one of its slots, or of a part's, or in something that stands there.
bool __cdecl HoldsPerson(ifaces::cTSObject *holder);
// 0x6b2f13: something stands in one of its slots, or of a part's.
bool __cdecl HasContents(ifaces::cTSObject *holder);
// 0x797db3: its placement type is 0xa7 (it moves without the deletion checks).
bool __cdecl IsPlacementTypeA7(ifaces::cTSObject *candidate);
// 0x797dcf: an object of placement type 0x25 that is marked free to sell moves with what stands on it.
bool __cdecl MovesWithContents(ifaces::cTSObject *holder);
// 0x797efd: the player may move it (or there is none).
bool __cdecl IsMovable(ifaces::cTSObject *candidate);

// 0x79796d: the setting that keeps the dormitory's own objects from being bought and sold.
bool __cdecl AreDormToolsDisabled();
// 0x797f27: with that setting, on a dormitory or a hotel in lot mode: a door, a window, or an object whose master
// definition's field 0x45 is 1, 8 or 0x80.
bool __cdecl BelongsToDorm(ifaces::cTSObject *candidate);

// ---- what may be done ----

// 0x7980b2: the object may be picked up.
bool __cdecl CanMoveObject(ifaces::cTSObject *moved, ObjectPlacement::SnapState *state);
// 0x79825f: the object may be sold.
bool __cdecl CanDeleteObject(ifaces::cTSObject *sold, ObjectPlacement::SnapState *state);
// 0x7985d3: the object may be put at the position with the facing.
bool __cdecl CanPlaceObject(ifaces::cTSObject *placed, const float *position, const int32_t *facing, float size,
                            ObjectPlacement::SnapState *state);
// 0x798558: the object may be put at the position with the facing it has.
bool __cdecl CanMoveObjectTo(ifaces::cTSObject *moved, const float *position, float size,
                             ObjectPlacement::SnapState *state);
// 0x7983e6: the object may be put in the container's slot with the facing it has.
bool __cdecl CanPutInSlot(ifaces::cTSObject *placed, ifaces::cTSObject *container, uint32_t slot,
                          ObjectPlacement::SnapState *state);
// 0x7981f2: the object may stay where it is.
bool __cdecl CanLeaveObject(ifaces::cTSObject *placed, ObjectPlacement::SnapState *state);
// 0x79802d: every object of the object table's group may be picked up.
bool __cdecl CanMoveGroup(uint32_t groupIndex, ObjectPlacement::SnapState *state);
// 0x797639: gives the group to the record when all of it may be picked up.
bool __cdecl PickUpGroup(uint32_t groupIndex, cTSUserToolUndoableModularStairs *undoable,
                         ObjectPlacement::SnapState *state);

// 0x7eaed0: the position is in one of the rooms. `object` is not used.
bool __cdecl IsInListedRoom(ifaces::cTSObject *object, const float *position, const std::vector<int32_t> *rooms,
                            ObjectPlacement::SnapState *state);

} // namespace placementrules
