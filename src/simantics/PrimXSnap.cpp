#include "simantics/PrimX.h"

#include "simantics/PrimSpatialHelpers.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "simantics/PrimXCommon.h"
#include "simantics/SimGeometry.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "rz/StaticGetters.h"

#include <cstring>

using namespace primX;

// Snap worker (0x5a6780) of SimAntics opcode 0x2e: tries to put the object at `goal` (or into a slot of `target`) and
// does so unless `testOnly` is set. A failure leaves its reason in `state` (or, for a room mismatch, `outcome`).
//
// `here` and `goal` are positions in world units with the level carried as an integer in the third word.

namespace {

// Whether anything of the person interface (query id 0x5a69d3d5) vetoes the object being treated as on the ground:
// the person data field 0x44 has bit 2 clear.
constexpr uint32_t kPersonInterfaceId = 0x5a69d3d5u;
constexpr uint32_t kPersonDataField = 0x44u;
constexpr uint32_t kPersonDataSkipBit = 4u;
constexpr float kBlockedRadius = 0.3f; // 0x3e99999a
constexpr int32_t kGraphKindForWalls = 5;
constexpr int32_t kErrorBlocked = 8;
constexpr int32_t kErrorOutsideLot = 2;

void Report(ObjectPlacement::SnapState *state, int32_t code, const nGZCompGeom::Vec3 &where)
{
    if (!state) return;
    const ObjectPlacement::SnapErrorReport report(code, ObjectPlacement::kOnGround, where);
    state->Add(report);
}

bool SameLevel(const nGZCompGeom::Vec3 &a, const nGZCompGeom::Vec3 &b)
{
    return std::memcmp(&a.z, &b.z, sizeof(float)) == 0;
}

} // namespace

uint32_t PrimXObject::SnapTo(nGZCompGeom::Vec3 here, nGZCompGeom::Vec3 goal, ifaces::cTSObject *target, int32_t slot,
                             bool ignoresRoom, bool ignoresWall, int32_t rotation, bool testOnly,
                             ObjectPlacement::SnapState *state, int16_t *outcome)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);

    int32_t tile[4];
    worldmath::PositionToTile(tile, &goal.x);
    nTSWorld::cIWorldDB *const worldDb = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());

    HeldRef person;
    if (self->QueryInterface(kPersonInterfaceId, &person.mObject) != 0) {
        const uint16_t data = As<ifaces::cITSPerson>(person.mObject)->GetPersonData(kPersonDataField, 1);
        if ((data & kPersonDataSkipBit) == 0 && ObjectPlacement::PositionBlocked(&goal.x, kBlockedRadius, true, false)) {
            Report(state, kErrorBlocked, goal);
            return 0;
        }
    }

    if (!ignoresRoom) {
        if (!worldDb->IsInside(reinterpret_cast<const nTSWorld::WorldTile *>(tile))) {
            Report(state, kErrorOutsideLot, goal);
            return 0;
        }
        const int16_t hereRoom = worldDb->GetPartitions()->GetRoomAtPosition(&here.x, 2, true);
        const int16_t goalRoom = worldDb->GetPartitions()->GetRoomAtPosition(&goal.x, 2, true);
        if (hereRoom != goalRoom) {
            if (outcome) *outcome = 2;
            return 0;
        }
    }

    if (!ignoresWall && SameLevel(here, goal)) {
        const float dx = goal.x - here.x;
        const float dy = goal.y - here.y;
        if (dx != 0.0f && dy != 0.0f) {
            nTSWorld::cIPartitionManager *const partitions = worldDb->GetPartitions();
            nTSWorld::cIWallGraph *const walls = partitions->GraphForKind(kGraphKindForWalls);
            worldstructure::WallSegment crossing;
            crossing.Unset();
            if (walls != nullptr && walls->AnyWallCrosses(&here.x, &goal.x, &crossing.from.x, nullptr, nullptr) &&
                worldstructure::FirstWallSideObject(&crossing.from.x) == nullptr &&
                partitions->HasWallSegment(&crossing)) {
                Report(state, kErrorBlocked, goal);
                return 0;
            }
        }
    }

    bool fits;
    if (target == nullptr) {
        int32_t notch = simgeom::FacingToNotchOffset(rotation & 0xffff);
        fits = ObjectPlacement::Validate(self, &goal.x, &notch, 0.0f, 0.0f, 0, state);
    } else {
        fits = primspatial::SpatialChecks::CanSnapIntoSlot(self, target, static_cast<uint32_t>(slot), state);
    }
    if (!fits) return 0;
    if (testOnly) return 1;

    self->BeginPlacementChange();
    if (target == nullptr) {
        self->SetPosition(&goal.x, 0, 0);
    } else {
        self->PutInContainerSlot(target, slot, 0);
    }
    int32_t notch = simgeom::FacingToNotchOffset(rotation & 0xffff);
    self->SetFacing(&notch, 0);
    self->EndPlacementChange();
    return 1;
}
