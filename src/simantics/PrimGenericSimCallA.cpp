#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscGate.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"
#include "simantics/GscObjectFlags.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallOriginals.h"
#include "simantics/PrimXCommon.h"

using primX::HeldRef;

// GenericSimCall (opcode 0x01) cases, group A: short bodies that are calls on the object, its context holder and the
// objects those return. Case numbers are the param word +4; every case ends with the value the original leaves in eax
// (the local at ebp-0x18, which the prologue sets to 1 unless a case says otherwise).

namespace {
constexpr uint32_t kDefaultResult = 1;
constexpr uint32_t kObjectFlag64 = 0x40;

// cTSObject (src/ts/cTSObject.h): LoadInteractionTable 0x534b60 (case 71), GetTileBytes 0x542660 (case 12),
// HasActiveAnimationState 0x533c20 (case 71), DumpTreeStack 0x57cfb0 (cases 1 and 3), SetDefaultDataWords 0x533f60
// (case 65).
struct ObjectInteractionTableView : padslots::PadAfter<cIGZUnknown, 85> {
    virtual uint8_t LoadInteractionTable(uint32_t a, uint32_t b, uint32_t c) = 0; // slot 88
};
struct ObjectTileView : padslots::PadAfter<cIGZUnknown, 98> {
    virtual void GetTileBytes(int8_t *pair) = 0; // slot 101
};
struct ObjectAnimationView : padslots::PadAfter<cIGZUnknown, 118> {
    virtual uint8_t HasActiveAnimationState() = 0; // slot 121
};
struct ObjectTreeStackView : padslots::PadAfter<cIGZUnknown, 257> {
    virtual uint32_t DumpTreeStack(uint32_t arg) = 0; // slot 260
};
struct ObjectDefaultDataView : padslots::PadAfter<cIGZUnknown, 347> {
    virtual void SetDefaultDataWords() = 0; // slot 350
};

// cITSInteraction (cTSInteraction.h): case 2 retargets the current interaction to the stack object.
struct InteractionSerialView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual uint8_t HasSerial() = 0; // slot 29
};
struct InteractionGroupObjectView : padslots::PadAfter<cIGZUnknown, 62> {
    virtual void SetGroupObject(void *obj) = 0; // slot 65
};
struct InteractionParametersView : padslots::PadAfter<cIGZUnknown, 69> {
    virtual void SetParameters(uint32_t zero, int32_t block) = 0; // slot 72
};

// cITSFamily slot 60 (0x49f480, GetRegistryEntry in src/ts): the family's net worth. The custom content export writes
// it as "NetWorth" and the lot info dialog shows it as money.
struct FamilyNetWorthView : padslots::PadAfter<cIGZUnknown, 57> {
    virtual int32_t GetNetWorth() = 0; // slot 60
};

// cITSSimulator (src/ts/cTSSimulator.h): SetGlobal 0x482340, SetGameSpeed 0x482530, Pause 0x481250, Unpause 0x481f40
// and AdjustActiveFamilyFunds 0x483100 (account, change).
struct SimulatorSpeedViewThrough16 : padslots::PadAfter<cIGZUnknown, 13> {
    virtual void SetGlobal(uint32_t a, uint32_t b) = 0; // slot 16
};
struct SimulatorSpeedViewThrough20 : padslots::PadAfter<SimulatorSpeedViewThrough16, 3> {
    virtual void SetGameSpeed(int32_t a, uint32_t b) = 0;  // slot 20
};
struct SimulatorSpeedView : padslots::PadAfter<SimulatorSpeedViewThrough20, 3> {
    virtual void Pause(uint32_t a) = 0;             // slot 24
    virtual void Unpause(uint32_t a) = 0;             // slot 25
};
struct SimulatorFundsView : padslots::PadAfter<cIGZUnknown, 41> {
    virtual void AdjustActiveFamilyFunds(uint32_t selector, uint32_t value) = 0; // slot 44
};

// cEdithObjectModule: FindObject (case 71), TryQueuedActionsWith 0x4252f0 (case 13), and the counted list at +0x1a44
// of objects that block changing the lot (cases 10 and 11; see cEdithObjectModule.h).
struct ObjectModuleLookupView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual void *FindObject(int32_t id) = 0; // slot 29
};
struct ObjectModuleQueuedActionsView : padslots::PadAfter<cIGZUnknown, 47> {
    virtual void TryQueuedActionsWith(void *obj) = 0; // slot 50
};
struct ObjectModuleLotBlockerView : padslots::PadAfter<cIGZUnknown, 64> {
    virtual void AddLotChangeBlocker(void *self) = 0; // slot 67
    virtual void RemoveLotChangeBlocker(void *self) = 0; // slot 68
};

// cITSGameStateController slot 24 (0xc3c264), asked by cases 17, 20, 26 and 80 before the lot check.
struct GameStatePendingSaveView : padslots::PadAfter<cIGZUnknown, 21> {
    virtual uint8_t HasPendingSaveTransition() = 0; // slot 24
};

// cITSSimulator (the object's +0x2c8): GetGlobal 0x480b30 and SetDateTime 0x4820f0 (hour, minute, day of week, day of
// month, month, year).
struct SimulatorGlobalView : padslots::PadAfter<cIGZUnknown, 12> {
    virtual int16_t GetGlobal(uint32_t selector) = 0; // slot 15
};
struct SimulatorDateTimeView : padslots::PadAfter<cIGZUnknown, 38> {
    virtual void SetDateTime(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) = 0; // slot 41
};

// cITSMainToolbar slot 23: the panel mode; 0xa is the cinematic mode.
struct MainToolbarView : padslots::PadAfter<cIGZUnknown, 20> {
    virtual int32_t PanelMode() = 0; // slot 23
};

// Case 35: cITSNeighborhood slot 13 is its group data, whose slot 18 (0x475050) finds the neighbour of a key; the
// rest of the chain reads that record.
struct NeighborhoodGroupDataView : padslots::PadAfter<cIGZUnknown, 10> {
    virtual void *GetGroupData() = 0; // slot 13
};
struct GroupDataView : padslots::PadAfter<cIGZUnknown, 15> {
    virtual void *QueryByKey(int32_t key) = 0; // slot 18
};
struct LotInfoBaseView : padslots::PadAfter<cIGZUnknown, 1> {
    virtual void *GetBaseLotInfo() = 0; // slot 4
};
struct BaseLotInfoTypeView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual uint16_t GetLotType() = 0; // slot 8
};

// cITSFamilyManager slot 10 (0x4b5640): the family living on a lot; cITSFamily slot 41 is its id (case 36).
struct FamilyByLotView : padslots::PadAfter<cIGZUnknown, 7> {
    virtual void *GetFamilyByLot(int32_t key) = 0; // slot 10
};
struct FamilyIdView : padslots::PadAfter<cIGZUnknown, 38> {
    virtual uint32_t GetFamilyId() = 0; // slot 41
};

// cITSNeighborManager slot 22 (0x4be980), with the neighbour and an unused word (case 38).
struct NeighborManagerRetireView : padslots::PadAfter<cIGZUnknown, 19> {
    virtual void RetireNeighbor(void *item, uint32_t flag) = 0; // slot 22
};

// cTSSGSystem slot 30 (0x254db0) stores case 63's argument in the scene graph system's word +0x2c4.
struct SGSystemView : padslots::PadAfter<cIGZUnknown, 27> {
    virtual void SetWord2C4(int32_t arg) = 0; // slot 30
};

} // namespace

// Cases 1 and 3 (identical bodies): dumps the object's tree stack.
uint32_t GenericSimCall::Case01_03()
{
    As<ObjectTreeStackView>(mSelf)->DumpTreeStack(0u);
    return kDefaultResult;
}

// Case 2: the stack object (throws 0xa without one) becomes the group object of the person's current interaction, when that
// has a serial, and gives it its definition field 0xcc as parameter. Throws 0x1c when the object is no person.
uint32_t GenericSimCall::Case02()
{
    ifaces::cTSObject *const obj = StackObject();
    HeldRef iface;
    As<ifaces::cTSObject>(mSelf)->QueryInterface(0x5a69d3d5u, &iface.mObject);
    if (!iface.mObject) Throw(0x1c);
    void *const helper = As<ifaces::cITSPerson>(iface.mObject)->GetCurrentInteraction();
    if (As<InteractionSerialView>(helper)->HasSerial() != 0) {
        As<InteractionGroupObjectView>(helper)->SetGroupObject(obj);
        ifaces::cITSObjectDefinition *const owner = As<ifaces::cITSObjectDefinition>(obj->GetAttributeTable());
        const int32_t block = owner->GetField(0xccu);
        As<InteractionParametersView>(helper)->SetParameters(0u, block);
    }
    return kDefaultResult;
}

// Case 5: result 0 unless there is a family with the number in argument 0; then its net worth is taken from the active
// family's funds. The original also asks for the neighborhood and drops the answer.
uint32_t GenericSimCall::Case05()
{
    uint32_t result = 0;
    ContextView()->GetLookupList();
    void *const entry = EntryTable()->FindEntry(static_cast<int32_t>(Arg(0)));
    if (entry) {
        ifaces::GscGate *const target = ContextView()->GetGate();
        const int32_t value = As<FamilyNetWorthView>(entry)->GetNetWorth();
        As<SimulatorFundsView>(target)->AdjustActiveFamilyFunds(2u, static_cast<uint32_t>(-value));
        result = 1;
    }
    return result;
}

// Case 10: from now on the object blocks a lot change (object module slot 67).
uint32_t GenericSimCall::Case10()
{
    ifaces::ObjectModule *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectModule();
    As<ObjectModuleLotBlockerView>(owner)->AddLotChangeBlocker(mSelf);
    return kDefaultResult;
}

// Case 11: the object no longer blocks a lot change (object module slot 68).
uint32_t GenericSimCall::Case11()
{
    ifaces::ObjectModule *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectModule();
    As<ObjectModuleLotBlockerView>(owner)->RemoveLotChangeBlocker(mSelf);
    return kDefaultResult;
}

// Case 12: argument 0 = -(first byte) - (second byte) of the stack object's tile bytes.
uint32_t GenericSimCall::Case12()
{
    ifaces::cTSObject *const obj = StackObject();
    // The pair is two signed bytes (read at +0 and +1); the local's real size is not known, so give the callee room.
    alignas(4) int8_t pair[16] = {};
    As<ObjectTileView>(obj)->GetTileBytes(pair);
    SetArg(0, static_cast<uint32_t>((-static_cast<int32_t>(pair[0])) - static_cast<int32_t>(pair[1])));
    return kDefaultResult;
}

// Case 13: tries the queued actions that wait for the stack object (looked up first).
uint32_t GenericSimCall::Case13()
{
    ifaces::cTSObject *const obj = StackObject();
    ifaces::ObjectModule *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectModule();
    As<ObjectModuleQueuedActionsView>(owner)->TryQueuedActionsWith(obj);
    return kDefaultResult;
}

// Case 14: simulation global 0x1f = argument 0.
uint32_t GenericSimCall::Case14()
{
    ifaces::GscGate *const target = ContextView()->GetGate();
    const uint32_t a0 = static_cast<uint16_t>(Arg(0));
    As<SimulatorSpeedView>(target)->SetGlobal(0x1fu, a0);
    return kDefaultResult;
}

// Case 17: argument 2 = -1; when a save transition is pending, argument 2 = 1 if the attribute check (0x57ee10) accepts
// (argument 0, simulation global 0x28).
uint32_t GenericSimCall::Case17()
{
    SetArg(2, 0xffffffffu);
    void *const holder = ContextView()->GetHolder();
    if (As<GameStatePendingSaveView>(holder)->HasPendingSaveTransition() == 0) return kDefaultResult;
    const int32_t a0 = Arg(0);
    const int32_t attr = As<SimulatorGlobalView>(Simulator())->GetGlobal(0x28u);
    if (CheckAttribute(a0, attr)) SetArg(2, 1);
    return kDefaultResult;
}

// Case 18: ends at once with 2 when the main toolbar's panel mode is 0xa. Otherwise argument 0 sets the clock: above 1 that
// game speed, 1 unpauses, anything else pauses.
uint32_t GenericSimCall::Case18()
{
    ifaces::GscGate *const target = ContextView()->GetGate();
    void *const singleton = GetCachedSingletonB();
    if (As<MainToolbarView>(singleton)->PanelMode() == 0xa) return 2;
    auto *const gate = As<SimulatorSpeedView>(target);
    if (Arg(0) > 1) {
        gate->SetGameSpeed(static_cast<int32_t>(Arg(0)), 0u);
    } else if (Arg(0) == 1) {
        gate->Unpause(1u);
    } else {
        gate->Pause(1u);
    }
    return kDefaultResult;
}

// Case 20: argument 2 = -1; when a save transition is pending: the attribute tail (see AttributeTail) for the family in
// argument 0.
uint32_t GenericSimCall::Case20()
{
    SetArg(2, 0xffffffffu);
    void *const holder = ContextView()->GetHolder();
    if (As<GameStatePendingSaveView>(holder)->HasPendingSaveTransition() == 0) return kDefaultResult;
    AttributeTail(holder, Arg(0), false);
    return kDefaultResult;
}

// Cases 26 and 80: argument 2 = -1; when a save transition is pending: argument 0 (0 means simulation global 0x28) and
// argument 1 go to the attribute check; argument 2 = 1 on a match.
uint32_t GenericSimCall::Case26_80()
{
    SetArg(2, 0xffffffffu);
    void *const holder = GetGameStateController();
    if (As<GameStatePendingSaveView>(holder)->HasPendingSaveTransition() == 0) return kDefaultResult;
    int16_t a0 = Arg(0);
    const int16_t a1 = Arg(1);
    if (a0 == 0) a0 = As<SimulatorGlobalView>(Simulator())->GetGlobal(0x28u);
    if (CheckAttribute(a1, a0)) SetArg(2, 1);
    return kDefaultResult;
}

// Case 33: marks the stack object's placement as changed.
uint32_t GenericSimCall::Case33()
{
    ifaces::cTSObject *const obj = StackObject();
    obj->MarkPlacementDirty();
    return kDefaultResult;
}

// Case 35: argument 1 = the type of the lot in argument 0, or 0xffff when there is none.
uint32_t GenericSimCall::Case35()
{
    uint16_t result = 0xffff;
    const int32_t a0 = Arg(0);
    void *const list = As<NeighborhoodGroupDataView>(ContextView()->GetLookupList())->GetGroupData();
    void *const found = As<GroupDataView>(list)->QueryByKey(a0);
    if (found) {
        void *const inner = As<LotInfoBaseView>(found)->GetBaseLotInfo();
        result = As<BaseLotInfoTypeView>(inner)->GetLotType();
    }
    SetArg(1, result);
    return kDefaultResult;
}

// Case 36: argument 1 = the number of the family that lives on the lot in argument 0, or 0xffff when there is none.
uint32_t GenericSimCall::Case36()
{
    uint32_t value = 0xffffffffu;
    const int32_t a0 = Arg(0);
    ifaces::GscEntryTable *const list = ContextView()->GetEntryTable();
    void *const found = As<FamilyByLotView>(list)->GetFamilyByLot(a0);
    if (found) value = As<FamilyIdView>(found)->GetFamilyId();
    SetArg(1, value & 0xffff);
    return kDefaultResult;
}

// Case 38: retires the neighbor in argument 0, when there is one.
uint32_t GenericSimCall::Case38()
{
    const int32_t a0 = Arg(0);
    auto *const list = ContextView()->GetPeopleTable();
    if (list) {
        void *const item = list->FindPerson(a0, 1u);
        if (item) As<NeighborManagerRetireView>(list)->RetireNeighbor(item, 1u);
    }
    return kDefaultResult;
}

// Case 63: hands argument 0 to the scene system's slot 30 (its word at +0x2c4).
uint32_t GenericSimCall::Case63()
{
    const int32_t a0 = Arg(0);
    void *const svc = gscorig::CachedObject211da3();
    As<SGSystemView>(svc)->SetWord2C4(a0);
    return kDefaultResult;
}

// Case 64: sets the simulation's date and time to the six argument words.
uint32_t GenericSimCall::Case64()
{
    uint16_t a[6];
    for (int i = 0; i < 6; ++i) a[i] = static_cast<uint16_t>(Arg(i));
    As<SimulatorDateTimeView>(Simulator())
        ->SetDateTime(uint32_t(a[0]), uint32_t(a[1]), uint32_t(a[2]), uint32_t(a[3]), uint32_t(a[4]), uint32_t(a[5]));
    return kDefaultResult;
}

// Case 65: sets the object's data words to their defaults.
uint32_t GenericSimCall::Case65()
{
    As<ObjectDefaultDataView>(mSelf)->SetDefaultDataWords();
    return kDefaultResult;
}

// Case 69: 0x57d860 with 4 (the original's result is the result).
uint32_t GenericSimCall::Case69()
{
    return gscflags::ObjectFlags(As<ifaces::cTSObject>(mSelf), 4u);
}

// Case 71: the object in argument 0 (none throws 0x17) loads its interaction table, with arguments 1 and 2 as bytes; the
// result is whether it did, 0 while the object has an active animation state.
uint32_t GenericSimCall::Case71()
{
    const int16_t a0 = Arg(0);
    const int16_t a1 = Arg(1);
    const int16_t a2 = Arg(2);
    ifaces::ObjectModule *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectModule();
    void *const obj = As<ObjectModuleLookupView>(owner)->FindObject(static_cast<int32_t>(a0));
    if (!obj) Throw(0x17);
    if (As<ObjectAnimationView>(obj)->HasActiveAnimationState() != 0) return 0;
    const uint8_t ok = As<ObjectInteractionTableView>(obj)->LoadInteractionTable(uint32_t(uint8_t(a1)), uint32_t(uint8_t(a2)), 1u);
    return ok != 0 ? 1 : 0;
}

// Case 73: the object in argument 0, when there is one, counts as available.
uint32_t GenericSimCall::Case73()
{
    const int32_t a0 = Arg(0);
    auto *const list = ContextView()->GetObjectTable();
    void *const obj = list->FindObject(a0);
    if (obj) As<ifaces::cTSObject>(obj)->SetAvailablePlacement(1u);
    return kDefaultResult;
}

// Case 77: 0x57d860 with 0x40.
uint32_t GenericSimCall::Case77()
{
    return gscflags::ObjectFlags(As<ifaces::cTSObject>(mSelf), static_cast<uint16_t>(kObjectFlag64));
}
