// What the player may do with an object in the buy and build modes (src/ts/ObjectPlacementPermissions.h). Built for size,
// as the original is.
#include "ts/ObjectPlacementPermissions.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectGroup.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/ObjectParts.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"

using ifaces::cITSObjectDefinition;
using ifaces::cTSObject;
using ifaces::TokenObjectInfo;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using objectparts::PartRef;

namespace {

constexpr uint32_t kPersonIid = 0x5a69d3d5;

// Attributes of an object.
constexpr uint32_t kPlayerActionsAttribute = 0x2b;
constexpr uint16_t kMayDelete = 2;
constexpr uint16_t kMayMove = 8;
constexpr uint16_t kMayDeleteWithPerson = 0x80;
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint32_t kUserCountAttribute = 0x3e;
constexpr uint32_t kFreeSaleAttribute = 0x6a;
constexpr uint16_t kFreeSaleBit = 2;

constexpr int16_t kPlacementType25 = 0x25;
constexpr int16_t kPlacementTypeA7 = 0xa7;

// Fields of an object definition.
constexpr uint32_t kUnidentifiedField45 = 0x45;

constexpr uint32_t kMoveFalseTree = 0x32; // an object with this tree decides itself whether it may be picked up

constexpr uint32_t kLotMode = 0x0bea28c2;
constexpr uint32_t kDormLotType = 2;
constexpr uint32_t kHotelLotType = 5;
constexpr int32_t kDoorKind = 8;
constexpr int32_t kWindowKind = 9;

// The simulation system's cheat that lifts every rule here.
bool IsEverythingAllowed() { return static_cast<cITSSimSystem *>(GetCachedSingletonC())->GetFlag41() != 0; }

// Whether `test` holds for something in the object's slots.
template <class Test> bool AnyInSlots(cTSObject *holder, Test test)
{
    const int32_t slots = holder->GetSlotCount();
    for (int32_t slot = 0; slot < slots; ++slot) {
        cTSObject *const held = holder->GetSlotObject(slot);
        if (held && test(held)) return true;
    }
    return false;
}

// The same for the slots of every part.
template <class Test> bool AnyInSlotsOfParts(cTSObject *holder, Test test)
{
    if (!holder->ForwardsPrimitives()) return AnyInSlots(holder, test);
    for (PartRef part = objectparts::LeadPart(holder); part; part = part->GetNextHost()) {
        if (AnyInSlots(part->GetMainObject(), test)) return true;
    }
    return false;
}

// The answer of a check that files its reasons in a SnapState when there is one.
class Verdict {
public:
    Verdict(cTSObject *object, SnapState *state) : mObject(object), mState(state) {}

    // One more reason against. False when there is nowhere to file it: the check is over.
    bool Refuse(placementrules::Refusal reason)
    {
        if (!mState) return false;
        mState->Add(SnapErrorReport(reason, mObject, 0));
        mAllowed = false;
        return true;
    }
    // A reason another check filed already.
    bool RefuseFiled()
    {
        mAllowed = false;
        return mState != nullptr;
    }
    bool IsAllowed() const { return mAllowed; }

private:
    cTSObject *mObject;
    SnapState *mState;
    bool mAllowed = true;
};

} // namespace

namespace placementrules {

// 0x797df7
bool __cdecl IsInUse(cTSObject *target)
{
    const auto hasUsers = [](cTSObject *part) {
        return static_cast<int16_t>(part->GetAttribute(kUserCountAttribute)) > 0;
    };
    if (hasUsers(target) || target->IsAttribute8Bit5Set()) return true;
    if (!target->ForwardsPrimitives()) return false;
    for (PartRef part = objectparts::LeadPart(target); part; part = part->GetNextHost()) {
        if (part->GetMainObject()->IsAttribute8Bit5Set() || hasUsers(part->GetMainObject())) return true;
    }
    return false;
}

// 0x797ab7
bool __cdecl AreContentsInUse(cTSObject *holder) { return AnyInSlotsOfParts(holder, IsInUse); }

// 0x797be3
bool __cdecl HoldsPerson(cTSObject *holder)
{
    return AnyInSlotsOfParts(holder, [](cTSObject *held) {
        cRZAutoRefCount<cIGZUnknown> person;
        return held->QueryInterface(kPersonIid, person.AsPPVoid()) || HoldsPerson(held);
    });
}

// 0x6b2f13
bool __cdecl HasContents(cTSObject *holder)
{
    return AnyInSlotsOfParts(holder, [](cTSObject *) { return true; });
}

// 0x797db3
bool __cdecl IsPlacementTypeA7(cTSObject *candidate)
{
    return static_cast<int16_t>(candidate->GetAttribute(kPlacementTypeAttribute)) == kPlacementTypeA7;
}

// 0x797dcf
bool __cdecl MovesWithContents(cTSObject *holder)
{
    return (holder->GetAttribute(kFreeSaleAttribute) & kFreeSaleBit) != 0 &&
           static_cast<int16_t>(holder->GetAttribute(kPlacementTypeAttribute)) == kPlacementType25;
}

// 0x797efd
bool __cdecl IsMovable(cTSObject *candidate)
{
    return !candidate || (candidate->GetAttribute(kFreeSaleAttribute) & kFreeSaleBit) != 0 ||
           (candidate->GetAttribute(kPlayerActionsAttribute) & kMayMove) != 0;
}

// 0x79796d
bool __cdecl AreDormToolsDisabled()
{
    gz::AnyBoolean disabled(false);
    ScopedRef settings{nullptr};
    AcquireSettingsService(&settings);
    if (settings.mObject) {
        const GZServiceString key("dormSpecificToolsDisabled");
        static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, &disabled);
    }
    const bool answer = disabled.mValue != 0;
    settings.ReleaseObject();
    return answer;
}

// 0x797f27
bool __cdecl BelongsToDorm(cTSObject *candidate)
{
    auto *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (!controller || controller->GetModeId() != kLotMode || !controller->GetNeighborhoodSubInfo()) return false;
    const auto lotType = [controller] {
        return static_cast<ifaces::cITSLotInfo *>(controller->GetNeighborhoodSubInfo())->GetLotType();
    };
    if (lotType() != kDormLotType && lotType() != kHotelLotType) return false;
    if (!AreDormToolsDisabled()) return false;
    if (candidate->ObjectKind() == kDoorKind || candidate->ObjectKind() == kWindowKind) return true;

    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const definitions = globals ? globals->GetObjectDefTable() : nullptr;
    if (!definitions) return false;
    const uint32_t guid = candidate->GetObjectInfo()->GetLinkedInfo()->GetDataId();
    auto *const record = static_cast<TokenObjectInfo *>(definitions->FindRecord(guid));
    cITSObjectDefinition *const definition = record ? record->GetDefinition() : nullptr;
    int32_t value;
    if (!definition || !definition->TryGetField(kUnidentifiedField45, &value)) return false;
    return value == 1 || value == 8 || value == 0x80;
}

// 0x7980b2
bool __cdecl CanMoveObject(cTSObject *moved, SnapState *state)
{
    if (IsEverythingAllowed()) return true;
    Verdict verdict(moved, state);
    if (!IsPlacementTypeA7(moved) && !CanDeleteObject(moved, state) && !verdict.RefuseFiled()) return false;

    if (moved->HasFalseTree(kMoveFalseTree)) {
        const bool agrees = moved->NotifyObjectFalseEvent(kMoveFalseTree, 0, nullptr, 1, 0) != 0;
        if (!agrees && !verdict.Refuse(kCannotMove)) return false;
        return verdict.IsAllowed();
    }
    if (!IsMovable(moved) && !verdict.Refuse(kCannotMove)) return false;
    if (HasContents(moved) && !MovesWithContents(moved) && !verdict.Refuse(kHasContents)) return false;
    return verdict.IsAllowed();
}

// 0x79825f
bool __cdecl CanDeleteObject(cTSObject *sold, SnapState *state)
{
    if (IsEverythingAllowed()) return true;
    Verdict verdict(sold, state);
    const auto may = [sold](uint16_t action) { return (sold->GetAttribute(kPlayerActionsAttribute) & action) != 0; };
    if (!may(kMayDelete) && !verdict.Refuse(kCannotDelete)) return false;
    if (IsInUse(sold) && !verdict.Refuse(kInUse)) return false;
    if (!may(kMayDeleteWithPerson) && HoldsPerson(sold) && !verdict.Refuse(kHoldsPerson)) return false;
    if (AreContentsInUse(sold) && !verdict.Refuse(kContentsInUse)) return false;
    if (BelongsToDorm(sold) && !verdict.Refuse(kCannotDelete)) return false;
    return verdict.IsAllowed();
}

// 0x7985d3
bool __cdecl CanPlaceObject(cTSObject *placed, const float *position, const int32_t *facing, float size, SnapState *state)
{
    if (IsEverythingAllowed()) return true;
    return !ObjectPlacement::ObjectOnByteTile(placed, position, facing, state) &&
           ObjectPlacement::Validate(placed, position, facing, size, 0.0f, 0, state);
}

// 0x798558
bool __cdecl CanMoveObjectTo(cTSObject *moved, const float *position, float size, SnapState *state)
{
    if (IsEverythingAllowed()) return true;
    const int32_t facing = moved->GetFacingNotch();
    return !ObjectPlacement::ObjectOnByteTile(moved, position, &facing, state) &&
           ObjectPlacement::ValidatePosition(moved, position, size, 0.0f, 0, state);
}

// 0x7981f2
bool __cdecl CanLeaveObject(cTSObject *placed, SnapState *state)
{
    auto *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (system && system->GetFlag41()) return true;
    const int32_t facing = placed->GetFacingNotch();
    float position[3];
    placed->GetDefinitionKey(position);
    return !ObjectPlacement::ObjectOnByteTile(placed, position, &facing, state) &&
           ObjectPlacement::ValidateInPlace(placed, state);
}

// 0x79802d
bool __cdecl CanMoveGroup(uint32_t groupIndex, SnapState *state)
{
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    ifaces::cITSObjectGroup *const group = objects ? objects->GetObjectGroup(groupIndex) : nullptr;
    if (!group) return false;

    bool allowed = true;
    const int32_t members = group->GetMemberCount();
    for (int32_t member = 0; member < members; ++member) {
        const auto id = static_cast<int16_t>(group->GetMemberId(member));
        auto *const object = static_cast<cTSObject *>(objects->FindObject(id));
        if (!object || CanMoveObject(object, state)) continue;
        if (!state) return false;
        allowed = false;
    }
    return allowed;
}

// 0x797639
bool __cdecl PickUpGroup(uint32_t groupIndex, cTSUserToolUndoableModularStairs *undoable, SnapState *state)
{
    if (!CanMoveGroup(groupIndex, state)) return false;
    undoable->TakeGroup(groupIndex);
    return true;
}

} // namespace placementrules
