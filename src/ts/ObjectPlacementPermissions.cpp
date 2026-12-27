// The two placement checks that are built for speed (src/ts/ObjectPlacementPermissions.h).
#include "ts/ObjectPlacementPermissions.h"

#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"
#include "simantics/PrimSpatialHelpers.h"
#include "ts/ObjectToolQueries.h"
#include "ts/cITSSlot.h"
#include "ts/cTSSimSystem.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldLotQueries.h"

namespace {

// Placement kinds of a slot that the player may not fill.
constexpr uint32_t kFirstReservedKind = 5;
constexpr uint32_t kLastReservedKind = 7;

} // namespace

namespace placementrules {

// 0x7983e6
bool __cdecl CanPutInSlot(ifaces::cTSObject *placed, ifaces::cTSObject *container, uint32_t slot,
                          ObjectPlacement::SnapState *state)
{
    nTSWorld::WorldPoint position;
    objecttool::SlotWorldPosition(&position, slot, container);
    if (static_cast<cITSSimSystem *>(GetCachedSingletonC())->GetFlag41()) return true;

    bool allowed = true;
    const int32_t facing = placed->GetFacingNotch();
    if (ObjectPlacement::ObjectOnByteTile(placed, &position.x, &facing, state)) {
        if (!state) return false;
        allowed = false;
    }
    if (!primspatial::SpatialChecks::CanSnapIntoSlot(placed, container, slot, state)) {
        if (!state) return false;
        allowed = false;
    }
    if (auto *const place = static_cast<cITSObjectSlot *>(container->GetSlot(slot))) {
        const uint32_t kind = place->GetPlacementKind();
        if (kind >= kFirstReservedKind && kind <= kLastReservedKind) return false;
    }
    return allowed;
}

// 0x7eaed0
bool __cdecl IsInListedRoom(ifaces::cTSObject *, const float *position, const std::vector<int32_t> *rooms,
                            ObjectPlacement::SnapState *state)
{
    if (!worldlot::PositionRoomIsListed(position, rooms)) return false;
    if (state) {
        state->Add(ObjectPlacement::SnapErrorReport(kInListedRoom, ObjectPlacement::kOnGround,
                                                    *reinterpret_cast<const ObjectPlacement::Vec3 *>(position)));
    }
    return true;
}

} // namespace placementrules
