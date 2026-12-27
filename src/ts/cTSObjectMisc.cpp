// A cTSObject's assorted small slots between 285 and 354: material overrides and model texture keys, its data
// tables, the interface and tree-sim forwards, and what it does after a primitive or a run (field map and conventions:
// src/ts/cTSObject.h). Every call on the object itself goes through its vtable, as the original's do.
#include "ts/cTSObject.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cObject.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSDataTables.h"
#include "ts/cTSObjectHeld.h"

#include <cstdint>

using tsobject_held::HeldVirtualBase;

namespace {

constexpr int32_t kPersonKind = 2;           // ObjectKind of a person
// Object kinds (the definition's object type).
constexpr int32_t kDoorKind = 8;
constexpr uint32_t kDiagonalWallFlags = 0x50; // wall placement flags (slot 153): a wall at the front right and front left
constexpr int32_t kStairsKind = 10;
constexpr int32_t kModularStairsKind = 11;
constexpr int32_t kModularStairsPortalKind = 12;
constexpr int32_t kSecondRoutingSlot = 1; // routing slot index 1 (slot 251 argument)
constexpr uint32_t kDefinitionField2B = 0x2b;
constexpr uint32_t kDefinitionDefaultRoomWeight = 0x2d;
constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kEntryTree24 = 0x24;      // the function table entry RunEntryTreeOf runs
constexpr uint32_t kCallTreeStackObject = 4; // CallTree's mode word for a tree run with an explicit stack object
constexpr uint32_t kDataWord7Changed = 0x91; // the message NotifyDataWord7Changed posts

// Object data words (mData) the slots here name.
constexpr size_t kDataWord7 = 7;
constexpr size_t kDataWord56 = 0x56;
// The links to the objects before and after this one (an elevator's floors, a portal's other end);
// RemoveCompanionObject (0x5aecf0) clears both.
constexpr size_t kDataCompanionLow = 0x50;
constexpr size_t kDataCompanionHigh = 0x51;

} // namespace

void cTSObject::AddModelSkinTextureKeys(void *sink)
{
    HeldVirtualBase model;
    if (As<ifaces::cTSObject>(this)->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, model.Out()) != 0) {
        static_cast<nTSSG::cIObject *>(model.Get())->AddSkinTextureKeys(sink);
    }
}

uint8_t *cTSObject::GetInventoryEntry() { return mInventoryEntry; }

uint32_t cTSObject::GetMaterialOverrideCount() { return static_cast<uint32_t>(mMaterialOverrides.size()); }

bool cTSObject::CopyMaterialOverridesFrom(ifaces::cTSObject *other)
{
    if (!other) return false;
    auto *const self = As<ifaces::cTSObject>(this);
    bool allApplied = true;
    for (uint32_t i = 0; i < other->GetMaterialOverrideCount(); ++i) {
        allApplied &= self->ApplyMaterialOverride(other->GetMaterialOverrideAt(i));
    }
    if (allApplied) self->SetPhaseState(1);
    return allApplied;
}

bool cTSObject::IsPersonOrHasField2B()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->ObjectKind() == kPersonKind) return true;
    return self->GetObjectInfo()->GetDefinition()->GetField(kDefinitionField2B) != 0;
}

void cTSObject::WriteNameInto(void *text)
{
    As<ifaces::cTSObject>(this)->GetNameInto(text, 0);
}

cITSDataTables *cTSObject::GetDataTables()
{
    if (!mDataTables) {
        GZCOM()->GetClassObject(cTSDataTables::kClassId, cTSDataTables::kInterfaceId, &mDataTables);
        mDataTables->SetDirty(0);
    }
    return mDataTables;
}

void cTSObject::SetDataTables(cITSDataTables *tables)
{
    cITSDataTables *const old = mDataTables;
    if (tables == old) return;
    if (tables) tables->AddRef();
    mDataTables = tables;
    if (old) old->Release();
}

bool cTSObject::IsKind8WithPlacementFlags50()
{
    auto *const self = As<ifaces::cTSObject>(this);
    return self->ObjectKind() == kDoorKind && (self->GetPlacementFlags() & kDiagonalWallFlags) != 0;
}

bool cTSObject::QueryEdithInterface(uint32_t iid, void **out)
{
    return static_cast<cIEdithObject &>(*this).QueryComponents(iid, out);
}

void cTSObject::RunEntryTreeOf(ifaces::cTSObject *other, uint16_t *args)
{
    const uint16_t treeId = static_cast<uint16_t>(other->GetEntryTreeId(kEntryTree24));
    if (treeId == 0) return;
    const uint16_t stackObjectId = As<ifaces::cTSObject>(this)->GetObjectId();
    const uint16_t subjectId = other->GetObjectId();
    As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->CallTree(other->GetTreeOwner(), subjectId, treeId, stackObjectId,
                                                kCallTreeStackObject, args, 0, 0);
}

void cTSObject::NegateSecondRoutingSlotRadius()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->ObjectKind() != kStairsKind && self->ObjectKind() != kDoorKind && self->ObjectKind() != kModularStairsKind &&
        self->ObjectKind() != kModularStairsPortalKind) {
        return;
    }
    if (static_cast<int32_t>(self->GetRoutingSlotCount()) <= 0) return;
    if (void *const slot = self->GetRoutingSlot(kSecondRoutingSlot)) {
        As<ifaces::cITSRoutingSlot>(slot)->SetNegatesActorRadius(true);
    }
}

void cTSObject::AfterPrimitive()
{
    if (mPlacementDirty && !mRefreshingPlacement) As<ifaces::cTSObject>(this)->UpdateRoutingObstacles();
}

void cTSObject::OnRunFinished(uint32_t /*actor*/, uint32_t /*succeeded*/)
{
    if (!mInitialized) return;
    auto *const self = As<ifaces::cTSObject>(this);
    if (mDataWord7Snapshot != mData[kDataWord7]) self->NotifyDataWord7Changed();
    if (mDataWord56Snapshot != mData[kDataWord56]) self->NotifyStateChanged();
}

void cTSObject::OnPhaseAdvance(uint32_t /*phase*/)
{
    As<ifaces::cTSObject>(this)->NegateSecondRoutingSlotRadius();
}

void cTSObject::NotifyDataWord7Changed()
{
    const uint16_t oldValue = mDataWord7Snapshot;
    const uint16_t newValue = As<ifaces::cTSObject>(this)->SnapshotDataWord7();
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZMessage2Standard *const message = new cRZMessage2Standard();
    message->AddRef();
    message->SetType(kDataWord7Changed);
    // The id and both values go out sign-extended from their words, as the original's movsx does.
    message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(mObjectId)));
    message->SetData2(static_cast<uint32_t>(static_cast<int16_t>(oldValue)));
    message->SetData3(static_cast<uint32_t>(static_cast<int16_t>(newValue)));
    server->MessageSend(message);
    message->Release();
}

void cTSObject::SetDefaultDataWords()
{
    mData[4] |= 1;
    mData[0x2a] |= 3;
    mData[0x2b] |= 0xa;
    mData[0x17] = 2;
    mData[0x1e] = 0;
    mData[0x28] |= 0x2020;
    mData[0x31] = 1;
    mData[0x4e] = 5;
}

uint32_t cTSObject::GetDefaultRoomWeight()
{
    return static_cast<uint32_t>(mDefinition->GetWordField(kDefinitionDefaultRoomWeight));
}

void cTSObject::RemoveCompanionObject()
{
    if (mCompanionObjectId != 0) {
        mContext->GetObjectTable()->RequestObjectDelete(mCompanionObjectId);
        mCompanionObjectId = 0;
    }
    mData[kDataCompanionLow] = 0;
    mData[kDataCompanionHigh] = 0;
}
