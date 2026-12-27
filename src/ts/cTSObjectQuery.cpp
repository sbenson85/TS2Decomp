// What a cTSObject's data words, definition and selector say about it: the small primary-vtable queries (field map and
// conventions: src/ts/cTSObject.h). Every call on the object itself goes through its vtable, as the original's do.
#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSTreeTable.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSObjectSelector.h"

#include <cstdint>

namespace {

// The definition's rug material word (slot 113).
constexpr uint32_t kFieldRugMaterial = 0x4c;

} // namespace

uint32_t cTSObject::GetModelSlotCount()
{
    return mModelSlots.Size();
}

void *cTSObject::GetModelSlot(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mModelSlots.Size()) return nullptr;
    return mModelSlots.mFirst[index];
}

ifaces::cITSTreeTable *cTSObject::GetInteractionTable(bool notify)
{
    if (mInteractionTable) return mInteractionTable;
    return mSelector->GetTreeTable(notify);
}

cITSBehavior *cTSObject::GetTreeOwner()
{
    return mSelector->GetBehavior();
}

cITSObjectFileRef *cTSObject::GetSourceFileRef()
{
    return mSelector->GetSourceFileRef();
}

ifaces::cIEdithObjectFunctionTable *cTSObject::GetFunctionTable()
{
    return mSelector->GetFunctionTable();
}

uint32_t cTSObject::GetEntryTreeId(uint32_t entry)
{
    return As<ifaces::cTSObject>(this)->GetFunctionTable()->GetTreeId(entry);
}

uint32_t cTSObject::GetEntryFalseTreeId(uint32_t entry)
{
    return As<ifaces::cTSObject>(this)->GetFunctionTable()->GetFalseTreeId(entry);
}

int32_t cTSObject::GetMasterDefinitionField3D()
{
    auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
    ifaces::GscObjectDefTable *const definitions = context->GetObjectDefTable();
    auto *const master = static_cast<cITSObjectSelector *>(
        definitions->FindMaster(reinterpret_cast<ifaces::cITSObjectSelector *>(mSelector)));
    if (!master) return 0;
    return master->GetDefinition()->GetField(0x3d);
}

bool cTSObject::IsKind8Or9()
{
    const int32_t kind = As<ifaces::cTSObject>(this)->ObjectKind();
    return kind == 8 || kind == 9;
}

bool cTSObject::IsKind5Object()
{
    return As<ifaces::cTSObject>(this)->ObjectKind() == 5;
}

bool cTSObject::IsKind2Object()
{
    return As<ifaces::cTSObject>(this)->ObjectKind() == 2;
}

bool cTSObject::IsKind9OrAttributeFlag400()
{
    return As<ifaces::cTSObject>(this)->ObjectKind() == 9 || (mData[8] & 0x400) != 0;
}

bool cTSObject::HasFlag0OrAttribute28Bit12()
{
    return (mData[8] & 1) != 0 || (mData[0x28] & 0x1000) != 0;
}

void cTSObject::SaveAnimationTempState()
{
    if (mTempsSaved) return;
    mTempsSaved = 1;
    for (int i = 0; i < 8; ++i) mSavedTemps[i] = mTemps[i];
    mSavedNextNode = mNextNode;
}

void cTSObject::RestoreAnimationTempState()
{
    if (!mTempsSaved) return;
    mNextNode = mSavedNextNode;
    for (int i = 0; i < 8; ++i) mTemps[i] = mSavedTemps[i];
    mTempsSaved = 0;
}

bool cTSObject::UnidentifiedSlot107()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (iface->ForwardsPrimitives()) return false;
    if (iface->IsKind8WithPlacementFlags50()) return true;
    return mDefinition && mDefinition->GetField(0x4e) != 0;
}

int32_t cTSObject::GetAttribute29Or69()
{
    const uint16_t flags = mData[0x6a];
    if (flags & 2) return 0;
    if (flags & 1) return static_cast<int16_t>(mData[0x69]);
    return static_cast<int16_t>(mData[0x29]);
}

int32_t cTSObject::GetScaledAttribute29Or69()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    const int32_t value = iface->GetAttribute29Or69();
    if (iface->HasAttributeF()) return value / 2;
    return value;
}

uint16_t cTSObject::GetRugMaterialKind()
{
    if (!mDefinition) return 0;
    return static_cast<uint16_t>(mDefinition->GetWordField(kFieldRugMaterial));
}

bool cTSObject::HasAutonomousInteractions()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (iface->ObjectKind() == 7) return false;
    // Only the object that is its own key (the lead of a multi-tile object) offers the interactions.
    if (iface->GetObjectKey() != reinterpret_cast<uintptr_t>(this)) return false;
    // Slot 87 answers with the object's cTSTreeTable (generated as InteractionTable; the handwritten interface names
    // the slots read here).
    auto *const table = reinterpret_cast<::cITSTreeTable *>(iface->GetInteractionTable(1));
    if (!table) return false;
    int32_t available = 0;
    if (static_cast<int32_t>(table->GetCount()) <= 0) return false;
    int32_t i = 0;
    do {
        cITSTreeTableEntry *const entry = table->GetEntry(i);
        if (!entry->IsAutonomyDisabled() && !entry->GetDebugOnly()) ++available;
        ++i;
    } while (i < static_cast<int32_t>(table->GetCount()));
    return available != 0;
}

int32_t cTSObject::GetDefinitionField45()
{
    return mSelector->GetMaster()->GetDefinition()->GetField(0x45);
}

bool cTSObject::ShouldDeleteOnLotReset()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (iface->ObjectKind() == 2) return true;
    if (iface->GetDefinitionField45() != 0) return false;
    return (mData[0x2b] & 0x10) == 0;
}

bool cTSObject::HasDefinitionFields27Or28Or45()
{
    return mDefinition->GetField(0x27) != 0 || mDefinition->GetField(0x28) != 0 ||
           mDefinition->GetField(0x45) != 0;
}

bool cTSObject::HasSlotFlag1A()
{
    const uint32_t treeId = As<ifaces::cTSObject>(this)->GetFunctionTable()->GetTreeId(0x1a);
    return static_cast<uint16_t>(treeId) != 0;
}

bool cTSObject::HasPostTransform()
{
    return As<ifaces::cTSObject>(this)->ModelHasPostTransform();
}

bool cTSObject::IsAttribute8Bit5Set()
{
    return (mData[8] >> 5) & 1;
}

bool cTSObject::IsAttribute8Bit9Set()
{
    return (mData[8] >> 9) & 1;
}

bool cTSObject::IsAttribute8Bit11Set()
{
    return (mData[8] >> 11) & 1;
}

bool cTSObject::IsAttribute8Bit12Set()
{
    return (mData[8] >> 12) & 1;
}

bool cTSObject::IsAttribute28Bit5Set()
{
    return (mData[0x28] >> 5) & 1;
}

bool cTSObject::HasAttribute3C()
{
    return mData[0x3c] != 0;
}

bool cTSObject::HasAttributeF()
{
    return mData[0xf] != 0;
}

bool cTSObject::HasPositiveAttribute27()
{
    return static_cast<int16_t>(mData[0x27]) > 0;
}
