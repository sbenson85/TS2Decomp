// nTSSG::cAnimatable's carrying slot (lane 261127q): cIAnimatable slot 9, CarryOutTransfer (0x274c20). See
// sg/cIAnimatable.h for what it answers and sg/cAnimatableFaces.h for the face layout.
//
// A take or put request (an animation request whose status word, GetStatus, is 0x65 or 0x66, set by the carry
// primitives) is carried out when its animation reaches the moment of the transfer: the object it names moves from
// where it is into the owner's carrying slot, or from that slot into a container slot or onto the floor ahead of the
// owner. The request's status then says it was done (0x67 taken, 0x68 put) or failed (-99).
#include "sg/cAnimatableFaces.h"

#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cIAnimRequest.h"
#include "simantics/SimGeometry.h"
#include "world/WorldTileMath.h"
#include "simantics/PrimSpatialHelpers.h"
#include "world/ObjectPlacement.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using ifaces::cTSObject;

// The request's status words (GetStatus): asked to take or put, done, and failed. A failed request is first marked
// -0x94, then -99 (the "object gone" value the restorer also uses).
constexpr int32_t kTake = 0x65, kPut = 0x66, kTaken = 0x67, kPutDown = 0x68;
constexpr int32_t kTransferFailed = -0x94, kObjectGone = -99;

// The object's model face (class, interface), as its owner answers it.
constexpr uint32_t kModelClass = 0xfa1c39f7, kIidModelFace = 0x1a34f3f4;

// How far ahead of the owner (along its local y axis) an object put on the floor lands: image constant 0xdb13e4.
constexpr float kDropAhead = 0.7f;

// The object attribute whose value the dropped object's facing notch must be a multiple of (when non-zero).
constexpr uint32_t kAttrFacingStep = 0x17;

// The carry transfer helpers bound to the animatable object being transferred.
struct CarryTransfer {
    cAnimatableMembers *mSelf;

    // 0x7e8aa0: whether `object` may go into `container`'s slot `slot` (no snap-test state here).
    bool CanPutInSlot(cTSObject *object, cTSObject *container, int32_t slot) const
    {
        return primspatial::SpatialChecks::CanSnapIntoSlot(object, container, static_cast<uint32_t>(slot), nullptr);
    }

    // Whether `object` may stand at `position` with `facing`, no sizes, no word and no flags (ObjectPlacement::Validate).
    bool CanPlace(cTSObject *object, const float *position, const int32_t *facing) const
    {
        return ObjectPlacement::Validate(object, position, facing, 0.0f, 0.0f, 0, 0);
    }

    // The object's model face's composition node (its vbptr word 2).
    static nGZSceneGraph::cICompositionTreeNode *NodeOf(void *model)
    {
        return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(ThroughVbTable(Bytes(model) + 4, 2));
    }

    // The owner simulator object, asked of the object's cIObject at each use.
    cTSObject *Owner() const { return mSelf->Object()->GetOwner(); }

    // The request's state and source done with: the source container and its slot cleared.
    static void Finish(cIAnimRequest *request, int32_t state)
    {
        request->SetStatus(state);
        request->SetTargetId(0);
        request->SetTargetSlot(-1);
    }

    // Take: the object, in no container when the request names no source (GetTargetId 0), or in the source's slot
    // GetTargetSlot, goes into the owner's slot `side`.
    bool Take(cIAnimRequest *request, cTSObject *object, uint32_t side) const
    {
        if (request->GetTargetId() == 0) {
            if (object->GetLinkedObject()) return false;
        } else {
            cTSObject *const container = object->GetLinkedObject();
            if (!container) return false;
            const int32_t slot = object->GetContainerSlot();
            if (int32_t(int16_t(container->GetObjectId())) != request->GetTargetId()) return false;
            if (slot != request->GetTargetSlot()) return false;
        }
        if (!CanPutInSlot(object, Owner(), int32_t(side))) return false;
        object->PutInContainerSlot(Owner(), int32_t(side), 1);
        Finish(request, kTaken);
        return true;
    }

    // The floor drop: the object set down ahead of the owner, on the tile centre there, facing away from the owner
    // (the notch rounded up to the object's facing step).
    bool PutOnFloor(cIAnimRequest *request, cTSObject *object) const
    {
        FaceRef model;
        if (!Owner()->FindModelInterface(kModelClass, kIidModelFace, model.Out())) return false;
        nGZSceneGraph::cRigidTransform world = NodeOf(model.p)->GetWorldTransform();
        float ahead[3] = {0.0f, kDropAhead, 0.0f};
        simgeom::RotateByQuaternion(ahead, world.Rotation());
        const float *const at = world.Translation();
        // The owner's level (cTSObject 36, named GetCategory for now), one below; the third word of the position is an
        // integer, as the tile functions read it.
        const int32_t level = int32_t(Owner()->GetCategory()) - 1;
        float spot[3] = {at[0] + ahead[0], ahead[1] + at[1], 0.0f};
        std::memcpy(&spot[2], &level, 4);
        float position[3];
        worldmath::PositionToTileCentre(position, spot);

        const float angle =
            static_cast<float>(std::atan2(static_cast<double>(-ahead[0]), static_cast<double>(ahead[1])));
        const uint16_t notch = static_cast<uint16_t>(worldmath::AngleToNotch(angle) - 4);
        int32_t turned = notch;
        if (const uint16_t step = object->GetAttribute(kAttrFacingStep)) {
            if (int32_t(int16_t(notch)) % int32_t(int16_t(step)) != 0) turned = notch + 1;
        }
        int32_t facing = simgeom::FacingToNotchOffset(turned);
        if (!CanPlace(object, position, &facing)) return false;
        object->SetFacing(&facing, 1);
        object->SetPosition(position, 0, 1);
        request->SetStatus(kPutDown);
        return true;
    }

    // Put: the object, in the owner's slot `side`, goes into the target's slot GetTargetSlot (the target GetTargetId),
    // or onto the floor when the request names none.
    bool Put(cIAnimRequest *request, cTSObject *object, uint32_t side, ifaces::GscObjectTable *objects) const
    {
        cTSObject *const container = object->GetLinkedObject();
        if (!container) return false;
        const int32_t slot = object->GetContainerSlot();
        const uint16_t ownerId = Owner()->GetObjectId();
        if (container->GetObjectId() != ownerId) return false;
        if (slot != int32_t(side)) return false;
        // The target's id: the low half of GetTargetId (asked once), none when zero.
        const uint16_t targetId = static_cast<uint16_t>(request->GetTargetId());
        if (targetId == 0) return PutOnFloor(request, object);

        auto *const target = static_cast<cTSObject *>(objects->FindObject(int16_t(targetId)));
        if (!target) return false;
        if (!CanPutInSlot(object, target, request->GetTargetSlot())) return false;
        object->PutInContainerSlot(target, request->GetTargetSlot(), 1);
        Finish(request, kPutDown);
        return true;
    }
};

} // namespace

// 0x274c20
bool __fastcall cAnimatableAdapters::CarryOutTransfer(void *face, void *, cIAnimRequest *request)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const int32_t state = request->GetStatus();
    if (state < 0 || state == kTaken || state == kPutDown) return false;

    auto *const object = static_cast<cTSObject *>(objects->FindObject(int16_t(request->GetObjectId())));
    if (!object) {
        request->SetStatus(kObjectGone);
        return false;
    }
    const uint32_t side = request->GetFlags() & 1;
    const CarryTransfer transfer{self};
    bool done = false;
    if (state == kTake) {
        done = transfer.Take(request, object, side);
    } else if (state == kPut) {
        done = transfer.Put(request, object, side, objects);
    }
    if (done) return true;
    request->SetStatus(kTransferFailed);
    request->SetStatus(kObjectGone);
    return false;
}

} // namespace animatable_faces
} // namespace nTSSG
