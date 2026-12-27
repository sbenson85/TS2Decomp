#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMisc.h"
#include "simantics/PrimGenericSimCallOriginalsB.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"
#include "world/ObjectPlacement.h"

using gscref::PlainRef;
using gscref::VBaseRef;

// GenericSimCall (opcode 0x01) cases, group L: 52 (the tile in front of an object) and 43 (can the object stand where it is).

namespace {
constexpr uint32_t kNoInterface = 0x1c;

// nTSWorld::cWorldDB (0x212e61) slots 39 and 71 (0xd0f850: the tile is inside a room).
struct WorldDBViewThrough39 : padslots::PadAfter<cIGZUnknown, 36> {
    virtual void *GetPartitions() = 0; // slot 39
};
struct WorldDBView : padslots::PadAfter<WorldDBViewThrough39, 31> {
    virtual uint8_t IsInside(const int32_t *tile) = 0; // slot 71
};

// cIPartitionManager slot 40 (0x81a6b0): the wall graph of one kind.
struct PartitionManagerView : padslots::PadAfter<cIGZUnknown, 37> {
    virtual void *GraphForKind(uint32_t level) = 0; // slot 40
};

// The wall graph's slot 19 (0x806c00): whether a line crosses a wall, and which (case 52).
struct WallGraphView : padslots::PadAfter<cIGZUnknown, 16> {
    virtual uint8_t AnyWallCrosses(const float *pos, const float *target, float *box, uint32_t a, uint32_t b) = 0; // slot 19
};

} // namespace

// Case 52 (result 1 when a tile was found, else 0): the own attribute interface (none throws 0x1c) gives its owner's position;
// the point 1.5 in front of it (the offset (0, 1.5, 0) turned by the direction notch of argument 0) is tested by the grid's
// level 3 (slot 19: from the position to the point, filling a box). The two tiles the box touches are compared by the squared
// distance of the owner's position to their centres (half a tile in): the nearer one that the tile service accepts (slot 71)
// and that has an object on it gives that object's slot 47 value into argument 1 (argument 1 is 0 otherwise).
uint32_t GenericSimCall::Case52()
{
    const uint16_t notch = static_cast<uint16_t>(Arg(0));
    PlainRef iface;
    As<ifaces::cTSObject>(mSelf)->QueryInterface(gscref::kAttributeIid, iface.Reset());
    if (!iface.Get()) Throw(kNoInterface);
    void *const tileService = gscorig::TileService();
    void *const grid = As<WorldDBView>(tileService)->GetPartitions();
    void *const level = As<PartitionManagerView>(grid)->GraphForKind(3u);
    ifaces::cTSObject *const owner = As<ifaces::cITSPerson>(iface.Get())->GetSimObject();
    float position[3];
    owner->GetDefinitionKey(position);
    float offset[3] = {0.0f, 1.5f, 0.0f}; // 0xdb32cc
    float rotation[4];
    gscorig::NotchQuaternion(rotation, notch);
    gscorig::RotateVector(offset, rotation);
    float target[3];
    target[0] = position[0] + offset[0];
    target[1] = position[1] + offset[1];
    target[2] = position[2]; // the third word is carried over untouched
    // The box the line test fills: {-1, -1, 0, -1, -1, 0} to start with (0x350d80).
    float box[6] = {-1.0f, -1.0f, 0.0f, -1.0f, -1.0f, 0.0f};
    if (As<WallGraphView>(level)->AnyWallCrosses(position, target, box, 0u, 0u) == 0) return 0;
    (void)TSGlobals()->GetObjectTable(); // the original reads the object table here and does not use it
    int32_t scratchA[4];
    int32_t scratchB[4];
    const int32_t *const rawA = gscorig::FirstTileOfBox(scratchA, box);
    const int32_t tileA[3] = {rawA[0], rawA[1], rawA[2]};
    const int32_t *const rawB = gscorig::SecondTileOfBox(scratchB, box);
    const int32_t tileB[3] = {rawB[0], rawB[1], rawB[2]};
    const float half = 0.5f; // 0xd9c694
    const float ax = position[0] - static_cast<float>(tileA[0]) - half;
    const float ay = position[1] - static_cast<float>(tileA[1]) - half;
    const float distanceA = ax * ax + ay * ay;
    const float bx = position[0] - static_cast<float>(tileB[0]) - half;
    const float by = position[1] - static_cast<float>(tileB[1]) - half;
    const float distanceB = bx * bx + by * by;
    SetArg(1, 0);
    const int32_t *const chosen = (distanceB > distanceA) ? tileA : tileB;
    if (As<WorldDBView>(tileService)->IsInside(chosen) != 0) {
        PlainRef standing(gscorig::ObjectOnTile(chosen, 0));
        const int32_t value = standing.Get() ? static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(standing.Get())->GetObjectId())) : 0;
        SetArg(1, static_cast<uint16_t>(value));
    }
    return 1;
}

// Case 43 (result 1 when the person may stand where it is, else 0): the object's person interface (none throws 0x1c), whose
// Sim's routing aggregate (0xbc66baec / 0x3c66baf1) must have no route and have stood for 1.5 seconds. Then every other person
// on the lot that has no route (neither a current nor a kept one) must be at least the threshold at 0xdaf06c away. With argument 0 not 1 the position itself must
// not be blocked (0x7e7e00 with the radius at 0xdb099c) and, for a door-like object (slot 48 or 49 of the attribute interface itself,
// not of its owner, answers yes), the point in front of it (offset by the kind, slot 21 of the interface: 0.5 for kind 2, the
// constant at 0xda03e0 for 4 and 8) must not be either; with argument 0 equal to 1 the same point test uses a radius that depends on
// the kind. At last the placement worker (0x7e8c60, mode 5; arguments: the owner, its reported position, the address of its direction
// handle) must accept the object. Difftested against 0x58bc50 (tests/simantics_prims_gsc_case43.cpp).
uint32_t GenericSimCall::Case43()
{
    PlainRef self;
    As<ifaces::cTSObject>(mSelf)->QueryInterface(gscref::kAttributeIid, self.Reset());
    if (!self.Get()) Throw(kNoInterface);
    auto *const selfPerson = As<ifaces::cITSPerson>(self.Get());
    bool ok = true;
    bool blocked = false;
    const bool modeOne = Arg(0) == 1;
    VBaseRef footprint;
    if (As<ifaces::cTSObject>(selfPerson->GetSimObject())->FindModelInterface(0xbc66baecu, 0x3c66baf1u, footprint.Reset()) != 0) {
        auto *const fp = As<gscview::RoutingAggregateView>(footprint.Get());
        if (fp->HasRoute() != 0) {
            blocked = true;
        } else if (1.5f > fp->SecondsSinceStart()) { // 0xdb32cc
            blocked = true;
        }
    }
    if (ok && !blocked) {
        gscview::ObjectPointerRange *const bounds =
            As<gscview::ObjectModulePersonsView>(As<ifaces::cTSObject>(selfPerson->GetSimObject())->GetObjectModule())->GetPersons();
        for (void **it = bounds->first; it != bounds->last; ++it) {
            void *const other = *it;
            if (other == self.Get()) continue;
            VBaseRef otherFootprint;
            auto *const otherPerson = As<ifaces::cITSPerson>(other);
            if (As<ifaces::cTSObject>(otherPerson->GetSimObject())->FindModelInterface(0xbc66baecu, 0x3c66baf1u, otherFootprint.Reset()) == 0) continue;
            auto *const otherFp = As<gscview::RoutingAggregateView>(otherFootprint.Get());
            if (otherFp->CurrentRoute() != 0) continue;
            if (otherFp->GetKeptRoute() != 0) continue;
            const float threshold = 0.6f; // 0xdaf06c
            // The original fetches both owners first (the other's, then ours), then asks each for its cell (the other's first).
            ifaces::cTSObject *const otherOwner = otherPerson->GetSimObject();
            ifaces::cTSObject *const ownOwner = selfPerson->GetSimObject();
            const int32_t *const otherCell = static_cast<const int32_t *>(otherOwner->GetFixedPosition());
            const int32_t *const ownCell = static_cast<const int32_t *>(ownOwner->GetFixedPosition());
            const float distance = gscmisc::FloatSqrt(gscmisc::ScaledDistanceSquared(ownCell, otherCell, 1.0f / 65536.0f)); // 0xdc87b8
            if (threshold > distance) {
                ok = false;
                break;
            }
        }
    }
    // The point `reach` in front of the owner's position, turned by the owner's direction (its facing notch, an eighth of a turn each).
    auto frontPoint = [&](float reach, float *point) {
        selfPerson->GetSimObject()->GetDefinitionKey(point);
        const int32_t turns = selfPerson->GetSimObject()->GetFacingNotch();
        const float angle = (static_cast<float>(turns) * 3.1415927f) / 4.0f; // 0xda77d8, 0xda03e4
        const float sine = gscorig::SineOf(angle);
        point[0] = point[0] + sine * reach;
        const float cosine = gscorig::CosineOf(angle);
        point[1] = point[1] + (-reach) * cosine;
    };
    if (ok && !blocked) {
        if (!modeOne) {
            float position[3];
            float *const reported = static_cast<float *>(selfPerson->GetSimObject()->GetDefinitionKey(position));
            if (gscorig::PositionBlocked(reported, 0.4f, 1, 1)) ok = false; // 0xdb099c
            if (selfPerson->IsPetCode19To50() || selfPerson->IsPetCodeAbove50()) {
                const int32_t kind = static_cast<int32_t>(selfPerson->BodyKind());
                float reach = 0.0f;
                if (kind == 2) reach = 0.5f; // 0xd9c694
                else if (kind == 4 || kind == 8) reach = 0.25f; // 0xda03e0
                float point[3];
                frontPoint(reach, point);
                if (gscorig::PositionBlocked(point, 0.4f, 1, 1)) ok = false; // 0xdb099c
            }
        } else {
            if (selfPerson->IsPetCode19To50() || selfPerson->IsPetCodeAbove50()) {
                const int32_t kind = static_cast<int32_t>(selfPerson->BodyKind());
                float reach = 0.0f;
                float radius = 1.0f; // 0xd9c698
                if (kind == 2) {
                    reach = 0.25f; // 0xda03e0
                    radius = 1.5f; // 0xdb32cc
                } else if (kind == 4 || kind == 8) {
                    reach = 0.125f; // 0xda74f4
                    radius = 0.75f; // 0xdac534
                }
                float point[3];
                frontPoint(reach, point);
                if (gscorig::PositionBlocked(point, radius, 1, 1)) ok = false;
            }
        }
    }
    if (ok && !blocked) {
        int32_t handle = selfPerson->GetSimObject()->GetFacingNotch();
        float position[3];
        float *const reported = static_cast<float *>(selfPerson->GetSimObject()->GetDefinitionKey(position));
        if (!ObjectPlacement::Validate(selfPerson->GetSimObject(), reported, &handle, 0.0f, 0.0f, 5u, nullptr)) ok = false;
    }
    return ok ? 1u : 0u;
}
