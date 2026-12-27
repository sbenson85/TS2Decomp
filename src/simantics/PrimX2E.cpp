#include "simantics/PrimXCommon.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscFrame.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "rz/RZAutoRef.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/SimGeometry.h"
#include "simantics/SnapReport.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/SnapState.h"
#include "world/WorldTileMath.h"

#include <vector>

using namespace primX;

// SimAntics opcode 0x2e, Snap (0x5a5210).
//
// Moves (snaps) the object onto a target: the stack object itself, the tile in front of it, or one of its routing slots.
// The target is worked out as a fixed-point tile position (16.16 x/y), a level, an optional object to be put into, a slot
// index and a rotation; then the worker SnapTo (0x5a6780) does the placing and reports what was in the way through a snap
// state. A failed snap leaves its reason in the object's attribute 0x34. The original also formats that reason as text when
// the globals' slot 31 says so, and then drops the text: only pure reads go into it, so it is left out here.

namespace {

using nGZCompGeom::Vec3;
using RoutingSlotList = std::vector<ifaces::cITSRoutingSlot *>;

constexpr uint32_t kAttributeRotation = 1;
constexpr uint32_t kAttributeSnapFailure = 0x34; // 0 none, 1 the Sim in the way was asked to move, 2 another room, else code + 2
constexpr uint32_t kFailureAskedToMove = 1;
constexpr uint32_t kFailureOutcome = 2;
constexpr int32_t kFailureCodeBase = 2;
constexpr uint32_t kIidPerson = 0x5a69d3d5;
constexpr uint32_t kClassRoutingAggregate = 0xbc66baec;
constexpr uint32_t kIidRoutingAggregate = 0x3c66baf1;
constexpr uint32_t kSlotHasCatalogNames = 0x20000; // cITSSlot::GetFlags
constexpr int32_t kReportObjectInTheWay = 0xc;
constexpr int32_t kObjectKindPerson = 2;

enum SnapMode : int16_t {
    kSnapToFrameSlot = 0, // the routing slot named by one of the frame's values
    kSnapOntoObject = 1,
    kSnapInFront = 2, // one tile from the stack object, the way it faces
    kSnapToSlot = 3,  // a routing slot by number
    kSnapToModuleSlot = 4, // an entry of the routing slot list of the stack object's module
};

// The operands of the node (param, 0x18 bytes).
struct SnapOperands {
    uint32_t mNodeHeader; // +0x00 (the node's own header word)
    int16_t mSlotNumber;  // +0x04
    int16_t mMode;        // +0x06 a SnapMode
    uint16_t mFlags;      // +0x08
    uint16_t mPad[2];     // +0x0a
    uint16_t mStartMode;  // +0x0e: 1 starts from the stack object's routing slot that argument 1 names
    uint8_t mRest[8];     // +0x10

    bool AsksPersonToMove() const { return (mFlags >> 1 & 1) != 0; }  // 0x57e4d0
    bool SlotFromArgument() const { return (mFlags >> 3 & 1) != 0; }  // 0x57e830
    bool IsTestOnly() const { return (mFlags >> 4 & 1) != 0; }        // 0x57e810
};
static_assert(sizeof(SnapOperands) == sizeof(PrimParamView), "SnapOperands layout");
static_assert(offsetof(SnapOperands, mStartMode) == 0xe, "SnapOperands layout");

// The first report of a snap state, with its counted reference to the object the report is about.
struct FirstReport : ::SnapErrorReport {
    explicit FirstReport(const ObjectPlacement::SnapState &state) : ::SnapErrorReport{}
    {
        reinterpret_cast<const SnapStateReports &>(state).BuildReport(this);
    }
    FirstReport(const FirstReport &) = delete;
    FirstReport &operator=(const FirstReport &) = delete;
    ~FirstReport()
    {
        if (mObject) As<cIGZUnknown>(mObject)->Release();
    }
};

// A reference to an object whose cIGZUnknown is a virtual base.
struct AggregateRef {
    RZAutoRef mRef{nullptr};
    AggregateRef() = default;
    AggregateRef(const AggregateRef &) = delete;
    AggregateRef &operator=(const AggregateRef &) = delete;
    ~AggregateRef() { mRef.ReleaseVirtualBase(); }
};

// Turns an offset by a facing (an object's rotation attribute).
void TurnToFacing(Vec3 &offset, int16_t rotation)
{
    float turn[4];
    simgeom::NotchQuaternion(turn, static_cast<uint16_t>(rotation));
    simgeom::RotateByQuaternion(&offset.x, turn);
}

int32_t ToFixed(float tiles)
{
    return static_cast<int32_t>(tiles * 65536.0f);
}

} // namespace

uint32_t PrimXObject::Prim2E(void *frame, const PrimParamView *param)
{
    const SnapOperands &operands = *reinterpret_cast<const SnapOperands *>(param);
    auto *const stackFrame = As<ifaces::GscFrame>(frame);
    auto *const self = As<ifaces::cTSObject>(this);

    ifaces::GscObjectTable *const objects = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    ifaces::cTSObject *const target = objects->GetObjectById(stackFrame->GetStackObjectId());
    if (!target) Raise(0x15);
    if (self->TestFlags(0x10000u) != 0 || self->TestFlags(0x20000u) != 0) Raise(0x17);

    primspatial::FixedOffset2D position{0, 0};
    int32_t level = 0;
    ifaces::cTSObject *container = nullptr;
    int32_t slot = 0;
    bool ignoresRoom = false, ignoresWall = false;
    int32_t rotation = 0;
    const float portalOffset = self->GetPortalPointOffset();

    const auto rotationOf = [](ifaces::cTSObject *object) {
        return static_cast<int16_t>(object->GetAttribute(kAttributeRotation));
    };
    // Asks the Sim in the way to step aside for `self`, with the priority of what `self` is doing (0 when it is no
    // person), and notes in `self` that it agreed.
    const auto askToStepAside = [&](ifaces::cTSObject *inTheWay) {
        int32_t priority = 0;
        HeldRef person;
        if (self->QueryInterface(kIidPerson, &person.mObject) != 0) {
            priority = static_cast<int32_t>(As<ifaces::cITSPerson>(person.mObject)->GetCurrentInteraction()->GetPriority());
        }
        HeldRef other;
        if (inTheWay->QueryInterface(kIidPerson, &other.mObject) == 0) return;
        AggregateRef routing;
        ifaces::cTSObject *const sim = As<ifaces::cITSPerson>(other.mObject)->GetSimObject();
        if (sim->FindModelInterface(kClassRoutingAggregate, kIidRoutingAggregate, &routing.mRef.mObject) == 0) return;
        if (static_cast<cITSRoutingObjectAggregate *>(routing.mRef.mObject)->StepAside(priority) != 0) {
            self->SetAttribute(kAttributeSnapFailure, kFailureAskedToMove);
        }
    };
    const auto takeTargetPosition = [&] {
        const int32_t *const fixed = static_cast<const int32_t *>(target->GetFixedPosition());
        position = {fixed[0], fixed[1]};
        level = target->GetCategory();
    };
    const auto isRoutingSlot = [&](int32_t index) {
        return index >= 0 && index < static_cast<int32_t>(target->GetRoutingSlotCount());
    };
    const auto routingSlotOffset = [&](int32_t index) {
        Vec3 offset{0, 0, 0};
        const float *const v = target->GetRoutingSlotOffset(&offset.x, static_cast<uint32_t>(index), portalOffset);
        return Vec3{v[0], v[1], v[2]};
    };

    if (operands.mMode == kSnapInFront) {
        takeTargetPosition();
        rotation = rotationOf(self);
        primspatial::FixedOffset2D step;
        step.FromDirection(rotationOf(target));
        position.mX += step.mX;
        position.mY += step.mY;
    } else if (operands.mMode == kSnapOntoObject) {
        takeTargetPosition();
        container = target;
        rotation = rotationOf(self);
    } else {
        ifaces::cITSRoutingSlot *entry;
        Vec3 offset{0, 0, 0};
        if (operands.mMode == kSnapToFrameSlot) {
            if (operands.mSlotNumber < 0 || operands.mSlotNumber >= stackFrame->GetValueCount()) Raise(8);
            slot = static_cast<int16_t>(stackFrame->GetValue(operands.mSlotNumber));
        } else if (operands.mMode == kSnapToSlot || operands.mMode == kSnapToModuleSlot) {
            slot = operands.SlotFromArgument() ? static_cast<int16_t>(self->GetArgument(0u)) : operands.mSlotNumber;
        } else {
            Raise(0x24);
        }
        if (operands.mMode == kSnapToModuleSlot) {
            const auto moduleSlots = [&]() -> const RoutingSlotList & {
                return *static_cast<const RoutingSlotList *>(target->GetObjectModule()->GetRoutingSlots());
            };
            if (slot < 0 || static_cast<uint32_t>(slot) >= moduleSlots().size()) Raise(0x1b);
            entry = moduleSlots()[static_cast<size_t>(slot)];
            simgeom::ReadObjectVector(&offset.x, static_cast<::cITSSlot *>(entry->GetSlotData()));
        } else {
            if (!isRoutingSlot(slot)) Raise(0x1b);
            entry = static_cast<ifaces::cITSRoutingSlot *>(target->GetRoutingSlot(static_cast<uint32_t>(slot)));
            offset = routingSlotOffset(slot);
        }

        if (entry->IsFacingRelative() != 0) {
            rotation = rotationOf(target);
            if ((static_cast<ifaces::cITSSlot *>(entry->GetSlotData())->GetFlags() & kSlotHasCatalogNames) != 0) {
                const int32_t facing = target->GetSlotFacing(entry->GetSlotData(), 0u);
                rotation += worldmath::FacingPtrToNotch(&facing);
            } else {
                rotation += entry->GetFirstApproachDirection();
            }
            rotation %= 8;
        } else {
            rotation = rotationOf(self);
        }

        if (entry->GetTargetSlotIndex() >= 0) {
            // The routing slot leads into a container slot of the stack object.
            if (target->GetSlot(entry->GetTargetSlotIndex()) == nullptr) Raise(0x20);
            takeTargetPosition();
            container = target;
            slot = entry->GetTargetSlotIndex();
        } else {
            // A free place: the slot's offset from the stack object, turned with it.
            level = target->GetCategory();
            Vec3 place{0, 0, 0};
            target->GetPlacedPosition(&place.x);
            TurnToFacing(offset, rotationOf(target));
            position = {ToFixed(place.x + offset.x), ToFixed(place.y + offset.y)};
            slot = 0;
        }
        ignoresRoom = entry->IgnoresRoom();
        ignoresWall = entry->IgnoresWall();
    }

    Vec3 goal{0, 0, 0};
    simgeom::PositionToFloats(&goal.x, &position.mX, level);
    Vec3 here{0, 0, 0};
    self->GetDefinitionKey(&here);
    if (operands.mStartMode == 1) {
        const int32_t startSlot = static_cast<int16_t>(self->GetArgument(1u));
        if (!isRoutingSlot(startSlot)) Raise(0x1b);
        Vec3 offset = routingSlotOffset(startSlot);
        TurnToFacing(offset, rotationOf(target));
        target->GetDefinitionKey(&here);
        here.x += offset.x;
        here.y += offset.y;
    }

    int16_t outcome = 0;
    ObjectPlacement::SnapState state;
    const uint32_t result = SnapTo(here, goal, container, slot, ignoresRoom, ignoresWall, rotation, operands.IsTestOnly(), &state, &outcome);
    HeldRef person; // held to the end, not otherwise used
    self->QueryInterface(kIidPerson, &person.mObject);
    self->SetAttribute(kAttributeSnapFailure, 0u);
    if (result == 1) return result;

    if (outcome != 0) {
        self->SetAttribute(kAttributeSnapFailure, kFailureOutcome);
        return result;
    }

    const FirstReport report(state);
    const int32_t code = static_cast<int32_t>(report.mCode);
    const auto hasReason = [&] { return static_cast<int16_t>(self->GetAttribute(kAttributeSnapFailure)) != 0; };
    if (code == kReportObjectInTheWay && report.mObject) {
        auto *const inTheWay = As<ifaces::cTSObject>(report.mObject);
        if (inTheWay->ObjectKind() == kObjectKindPerson && operands.AsksPersonToMove()) askToStepAside(inTheWay);
        if (!hasReason()) self->SetAttribute(kAttributeSnapFailure, static_cast<uint32_t>(code + kFailureCodeBase));
    }
    if (!hasReason()) self->SetAttribute(kAttributeSnapFailure, static_cast<uint32_t>(code + kFailureCodeBase));
    return result;
}
