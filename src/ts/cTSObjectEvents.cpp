// A cTSObject's tree events, placement changes and slot updates: the primary-vtable slots 173-258 that run trees, nest
// placement changes or replace counted slots (field map and conventions: src/ts/cTSObject.h). Every call on the
// object itself goes through its vtable, as the original's do.
#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"

#include <cstdint>

namespace {

// Object events the slots below send (NotifyObjectEvent, slot 238).
constexpr uint32_t kEventTransformChanged = 0xb;
constexpr uint32_t kEvent12 = 0xc;
constexpr uint32_t kEvent49 = 0x31;
constexpr uint32_t kEvent50 = 0x32;

// Simulator globals StampCreationDate copies (cTSSimulator::GetGlobal).
constexpr int32_t kGlobalTimeOfDay = 0;
constexpr int32_t kGlobalDay = 1;
constexpr int32_t kGlobalDayOfWeek = 5;
constexpr int32_t kGlobalMonth = 7;
constexpr int32_t kGlobalYear = 8;

// Error kinds FinishReset reports to the object registry (GscObjectTable::NotifyObjectError).
constexpr uint32_t kErrorKindAttribute3C = 2;
constexpr uint32_t kErrorKindAutonomous = 8;

// Puts the counted `slot` at `slots[index]` (taking a reference, dropping the old entry's) when `index` is in range,
// `slot` is set and differs from the entry. The original holds its own reference to `slot` while it works.
void ReplaceCountedSlot(RefPtrVector &slots, int32_t index, cIGZUnknown *slot)
{
    const cRZAutoRefCount<cIGZUnknown> held(slot);
    if (index < 0 || static_cast<uint32_t>(index) >= slots.Size() || !held) return;
    auto *const old = static_cast<cIGZUnknown *>(slots.mFirst[index]);
    if (old == held.Get()) return;
    held->AddRef();
    slots.mFirst[index] = held.Get();
    if (old) old->Release();
}

} // namespace

void cTSObject::SetVerticalExtent(float bottom, float top)
{
    mExtentTop = top;
    mExtentBottom = bottom;
}

void cTSObject::PlaceInContainerSlot(ifaces::cTSObject *container, int32_t slot)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->BeginPlacementChange();
    self->PutInContainerSlot(container, slot, 1);
    self->EndPlacementChange();
    if (!self->ForwardsPrimitives()) self->NotifyTransformChanged();
}

void cTSObject::NotifyEvent12()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->ForwardsPrimitives()) self->NotifyObjectEvent(kEvent12, 0, nullptr, 0, 0);
}

void cTSObject::NotifyEvent50()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->ForwardsPrimitives()) self->NotifyObjectEvent(kEvent50, 0, nullptr, 0, 0);
}

void cTSObject::NotifyEvent49AndRemoveCompanion()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->ForwardsPrimitives()) self->NotifyObjectEvent(kEvent49, 0, nullptr, 0, 0);
    self->RemoveCompanionObject();
}

void cTSObject::GetCellPosition(int32_t *cellXY, int32_t *level, ifaces::cTSObject **container, int16_t *containerSlot,
                                uint8_t *available)
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->IsAvailable()) {
        *available = 1;
        const auto *const position = static_cast<const int32_t *>(self->GetFixedPosition());
        cellXY[0] = position[0];
        cellXY[1] = position[1];
    } else {
        *available = 0;
        cellXY[0] = -0x10000; // -1.0 in 16.16
        cellXY[1] = -0x10000;
    }
    *level = static_cast<int32_t>(mLevel);
    *container = self->GetLinkedObject();
    *containerSlot = self->GetContainerSlot();
}

void cTSObject::LoadOrQueueModel()
{
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->LoadOrQueueModel();
}

void cTSObject::UnidentifiedSlot203()
{
    As<ifaces::cTSObject>(this)->UnidentifiedSlot341();
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->UnidentifiedSlot47();
}

void cTSObject::NotifyTransformChanged()
{
    As<ifaces::cTSObject>(this)->NotifyObjectEvent(kEventTransformChanged, 0, nullptr, 0, 0);
}

void cTSObject::BeginPlacementChange()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (mPlacementNesting == 0) {
        self->UnplaceFootprintIfPlaced();
        const int32_t count = static_cast<int32_t>(self->GetSlotCount());
        for (int32_t i = 0; i < count; ++i) {
            ifaces::cTSObject *const held = self->GetSlotObject(i);
            if (held && held != self) held->BeginPlacementChange();
        }
    }
    ++mPlacementNesting;
}

void cTSObject::EndPlacementChange()
{
    if (mPlacementNesting <= 0) return;
    if (--mPlacementNesting != 0) return;
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t count = static_cast<int32_t>(self->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cTSObject *const held = self->GetSlotObject(i);
        if (held && held != self) held->EndPlacementChange();
    }
    self->ApplyPlacementChange();
}

void cTSObject::UnplaceFootprintIfPlaced()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (mInitialized && !self->GetLinkedObject() && self->IsAvailable()) self->UnplaceFootprintRects();
}

void cTSObject::ApplyPlacementChange()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (mAppliedOwnerId != static_cast<int16_t>(mData[0x1d])) self->ApplyOwnerIdChange();
    if (mAppliedOwnerData != mOwnerData) self->ApplyOwnerDataChange();
    if (mInitialized && !self->GetLinkedObject() && self->IsAvailable()) self->PlaceFootprintRects();
    self->UpdateCompanionObject();
}

uint32_t cTSObject::UnidentifiedSlot232(uint32_t arg)
{
    auto *const self = As<ifaces::cTSObject>(this);
    return self->UnidentifiedSlot349(arg, self->GetObjectId());
}

void cTSObject::FinishReset()
{
    auto *const self = As<ifaces::cTSObject>(this);
    auto *const registry = As<ifaces::GscObjectTable>(mObjectRegistry);
    registry->NotifyObjectError(static_cast<int16_t>(mObjectId), kErrorKindAttribute3C, self->HasAttribute3C());
    registry->NotifyObjectError(static_cast<int16_t>(mObjectId), kErrorKindAutonomous,
                                self->HasAutonomousInteractions());
}

uint8_t cTSObject::RunObjectToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart)
{
    return As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))
        ->RunToCompletion(actor, reportSuccess, announceStart);
}

uint8_t cTSObject::NotifyObjectEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag,
                                     bool keepTemps)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const uint16_t tree = static_cast<uint16_t>(self->GetFunctionTable()->GetTreeId(eventKind));
    if (tree == 0) return 0;
    return self->RunTree(self->GetTreeOwner(), subjectId, tree, args, 0, flag, keepTemps);
}

uint8_t cTSObject::NotifyObjectFalseEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag,
                                          bool keepTemps)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const uint16_t tree = static_cast<uint16_t>(self->GetFunctionTable()->GetFalseTreeId(eventKind));
    if (tree == 0) return 0;
    return self->RunTree(self->GetTreeOwner(), subjectId, tree, args, 0, flag, keepTemps);
}

void cTSObject::ReportAnimError(const char *message, bool flag)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->RunTreeByName(self->GetTreeOwner(), 0, const_cast<char *>(message), nullptr, flag, 0, 0);
}

uint8_t cTSObject::RunTree(ifaces::TreeOwner *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args,
                           uint32_t result, uint32_t flag, uint8_t keepTemps)
{
    auto *const treeSim = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this));
    if (!keepTemps) return treeSim->CallTree(owner, subjectId, treeId, mObjectId, 1, args, result, flag);
    uint16_t saved[8];
    for (int i = 0; i < 8; ++i) saved[i] = mTemps[i];
    const uint8_t ran = treeSim->CallTree(owner, subjectId, treeId, mObjectId, 1, args, result, flag);
    for (int i = 0; i < 8; ++i) mTemps[i] = saved[i];
    return ran;
}

void cTSObject::AddRoutingSlot(int32_t index, cIGZUnknown *slot)
{
    ReplaceCountedSlot(mRoutingSlots, index, slot);
}

void cTSObject::SetModelSlot(int32_t index, cIGZUnknown *slot)
{
    ReplaceCountedSlot(mModelSlots, index, slot);
}

void cTSObject::StampCreationDate()
{
    void *const simulator = As<ifaces::cITSGlobals>(mContext.Get())->GetSimulator();
    if (!simulator) return;
    auto *const sim = As<ifaces::cTSSimulator>(simulator);
    mData[0x2d] = sim->GetGlobal(kGlobalYear);
    mData[0x2e] = sim->GetGlobal(kGlobalMonth);
    mData[0x2f] = sim->GetGlobal(kGlobalDay);
    mData[0x18] = sim->GetGlobal(kGlobalTimeOfDay);
    mData[0x15] = sim->GetGlobal(kGlobalDayOfWeek);
}

void cTSObject::PrepareNeedStep()
{
    int16_t years = 0;
    int16_t months = 0;
    int16_t days = 0;
    if (void *const simulator = As<ifaces::cITSGlobals>(mContext.Get())->GetSimulator()) {
        auto *const sim = As<ifaces::cTSSimulator>(simulator);
        years = static_cast<int16_t>(sim->GetGlobal(kGlobalYear) - mData[0x2d]);
        months = static_cast<int16_t>(sim->GetGlobal(kGlobalMonth) - mData[0x2e]);
        days = static_cast<int16_t>(sim->GetGlobal(kGlobalDay) - mData[0x2f]);
    }
    if (days < 0) --months;
    if (months < 0) {
        months = static_cast<int16_t>(months + 12);
        --years;
    }
    mData[0x12] = static_cast<uint16_t>(years);
    mData[0x30] = static_cast<uint16_t>(months + years * 12);
}
