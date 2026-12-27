// A cTSObject's state and owner-data notices (slots 56 / 210), its routing slots' catalog names (81 / 82), its own
// interaction table (88), its claim label (112), ending an action after a tree error (237), running and queueing trees
// (241 / 247 / 248), the inventory guid (312 / 313) and finding a material's anim index (351). Field map and
// conventions: src/ts/cTSObject.h. Calls on the object itself go through its vtable, as the original's do.
#include "ts/cTSObject.h"

#include "gz/cGZMessageServer2.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cTSAnimTable.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/BconTable.h" // ResourceKey
#include "simantics/TreeFrame.h"
#include "simantics/TreeSimInternal.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>

using tsobject_held::HeldTSString;

namespace {

constexpr uint32_t kStateChangedMessage = 0x92;     // slot 56: id, old data word 0x56 snapshot, new snapshot
constexpr uint32_t kOwnerDataChangedMessage = 0x90; // slot 210: id, old owner data, new owner data
constexpr uint32_t kInteractionTableMessage = 0xa3; // slot 88: the object, the caller's byte, the old table

constexpr size_t kDataClaimLabelFlags = 0x62;   // data word 0x62: bit 0 set when the object has a claim label
constexpr size_t kDataInteractionTable = 0x6b;  // data word 0x6b: groupSource << 8 | instance of the own table, or 0

constexpr uint32_t kRoutingSlotCatalogFlag = 0x20000; // cITSSlot::GetFlags: the slot's names are in the catalog
constexpr uint16_t kSlotNamesTable = 0x90;            // string table of the routing slots' comma-separated names
constexpr uint16_t kClaimLabelTable = 0x94;           // string table holding the claim label as entry 1
constexpr uint16_t kClaimLabelEntry = 1;
constexpr const char *kNameDelimiter = ",";

// The tree-table resource the own interaction table is loaded as: type, group, instance; asked as kTreeTableIid.
constexpr uint32_t kTreeTableResourceType = 0x54544142;
constexpr uint32_t kTreeTableIid = 0xbb5a2041;
constexpr uint32_t kGZIIDUnknown = 1;

// Slot 112: floor tiles and rugs (kind 0x13) have a fixed claim token, chosen by attribute 0x3b, the category: a
// driveway, or a rug or dance floor.
constexpr int32_t kTilesKind = 0x13;
constexpr uint32_t kAttributeCategory = 0x3b;
constexpr uint16_t kDrivewayCategory = 0x68;
constexpr uint16_t kRugCategory = 0x6d;

constexpr uint32_t kStatePendingErrorCode = 1u << 8; // mStateFlags bit 8: the tree sim has an error code to read

// The material suffixes slot 351 looks for in the material's name, in this order.
constexpr const char *kMaterialSuffixes[] = {"_dirty", "_clean", "_lit", "_unlit"};
constexpr uint32_t kMaterialAnimTable = 0x88; // the anim table of material names (cITSObjectSelector::LoadAnimTable)
constexpr const char *kCresSuffix = "_cres";
constexpr uint32_t kCresSuffixLength = 5;

// Error codes thrown as a short, when the caller asks for it (`throwOnFail`).
constexpr int16_t kErrorNotRoutingSlot = 0x1b;
constexpr int16_t kErrorNoCatalog = 0x5c;
constexpr int16_t kErrorNoSuchName = 0x5d;

// The routing slot's names: the catalog's string 0x90 entry GetUnidentified1C + 1, in the tree owner's private group.
uint16_t SlotNamesEntry(cITSSlot *slot)
{
    return static_cast<uint16_t>(slot->GetUnidentified1C() + 1);
}

// Holds a reference for the length of a call: released when the frame ends, normally or by an exception.
class HeldSelf {
public:
    explicit HeldSelf(ifaces::cTSObject *object) : mObject(object) { mObject->AddRef(); }
    HeldSelf(const HeldSelf &) = delete;
    HeldSelf &operator=(const HeldSelf &) = delete;
    ~HeldSelf() { mObject->Release(); }

private:
    ifaces::cTSObject *mObject;
};

} // namespace

void cTSObject::NotifyStateChanged()
{
    const int16_t oldValue = static_cast<int16_t>(mDataWord56Snapshot);
    const auto newValue = static_cast<int16_t>(As<ifaces::cTSObject>(this)->SnapshotDataWord56());
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZMessage2Standard *const message = new cRZMessage2Standard();
    message->AddRef();
    message->SetType(kStateChangedMessage);
    // The id and both snapshots go out sign-extended.
    message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(mObjectId)));
    message->SetData2(static_cast<uint32_t>(oldValue));
    message->SetData3(static_cast<uint32_t>(newValue));
    server->MessageSend(message);
    message->Release();
}

uint32_t cTSObject::GetRoutingSlotSubCount(cITSSlot *slot, uint8_t throwOnFail)
{
    if (!(slot->GetFlags() & kRoutingSlotCatalogFlag)) return 0;
    if (!As<ifaces::cTSObject>(this)->GetObjectInfo()) {
        if (throwOnFail) throw kErrorNoCatalog;
        return 0;
    }
    const uint16_t entry = SlotNamesEntry(slot);
    auto *const owner = As<cITSBehavior>(As<ifaces::cTSObject>(this)->GetTreeOwner());
    HeldTSString names(kSlotNamesTable, entry, owner->GetPrivateGroup());
    uint32_t count = 1;
    for (const char *p = names.Get()->mString.ToChar(); *p; ++p)
        if (*p == ',') ++count;
    return count;
}

uint8_t cTSObject::GetSlotName(cITSSlot *slot, uint32_t index, cIGZString *name, uint8_t throwOnFail)
{
    auto *const self = As<ifaces::cTSObject>(this);
    name->FromChar("");
    if (!slot || !(slot->GetFlags() & kRoutingSlotCatalogFlag)) {
        if (throwOnFail) throw kErrorNotRoutingSlot;
        return 0;
    }
    if (!self->GetObjectInfo()) {
        if (throwOnFail) throw kErrorNoCatalog;
        return 0;
    }
    const uint16_t entry = SlotNamesEntry(slot);
    auto *const owner = As<cITSBehavior>(self->GetTreeOwner());
    HeldTSString names(kSlotNamesTable, entry, owner->GetPrivateGroup());
    cRZString &text = names.Get()->mString;
    cRZString piece;
    // Each pass splits the next name off the front; the last name is what remains once no comma is left.
    for (uint32_t i = 0; i <= index; ++i) {
        if (text.Find(kNameDelimiter, 0, true) == -1) {
            if (i != index) {
                if (throwOnFail) throw kErrorNoSuchName;
                return 0;
            }
            piece.mString = text.mString;
        } else {
            cRZString prefix;
            rzini::SplitOff(text, kNameDelimiter, prefix);
            piece.mString = prefix.mString;
        }
    }
    rzini::TrimBoth(piece);
    name->Copy(piece);
    return 1;
}

bool cTSObject::LoadInteractionTable(uint8_t instance, uint8_t groupSource, uint32_t messageData)
{
    auto *const self = As<ifaces::cTSObject>(this);
    ifaces::cITSTreeTable *const oldTable = mInteractionTable;
    if (oldTable) oldTable->AddRef();
    ifaces::cITSTreeTable *newTable = nullptr;
    if (instance != 0) {
        uint32_t group = kResourceGroupDefault;
        // No null checks on the behaviour or its source (0x534b60 calls through them unchecked).
        if (groupSource == 0) group = mSelector->GetBehavior()->GetPrivateSource()->GetGroup();
        else if (groupSource == 1) group = mSelector->GetBehavior()->GetSemiGlobalSource()->GetGroup();
        ResourceKey key = {kTreeTableResourceType, group, instance, 0};
        void *resource = nullptr;
        As<ifaces::SimServiceC>(mServiceC.Get())->GetResource(&key, kTreeTableIid, &resource);
        newTable = static_cast<ifaces::cITSTreeTable *>(resource);
    }
    const bool changed = mInteractionTable != newTable;
    if (changed) {
        if (newTable) newTable->AddRef();
        ifaces::cITSTreeTable *const replaced = mInteractionTable;
        mInteractionTable = newTable;
        if (replaced) replaced->Release();
    }
    mData[kDataInteractionTable] =
        mInteractionTable ? static_cast<uint16_t>(groupSource << 8 | instance) : static_cast<uint16_t>(0);
    if (changed) {
        cRZMessage2Standard *const message = new cRZMessage2Standard();
        message->AddRef();
        message->SetType(kInteractionTableMessage);
        void *unknown = nullptr;
        self->QueryInterface(kGZIIDUnknown, &unknown);
        auto *const object = static_cast<cIGZUnknown *>(unknown);
        message->SetIGZUnknown(object);
        message->SetData1(static_cast<uint8_t>(messageData));
        message->SetVoid2(oldTable);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
        if (object) object->Release();
        message->Release();
    }
    if (oldTable) oldTable->Release();
    if (newTable) newTable->Release();
    return changed;
}

bool cTSObject::GetClaimLabel(cRZString *label)
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->ObjectKind() == kTilesKind) {
        // Internal model-name tokens, not player-facing text: cement, linoleum and carpet.
        const uint16_t category = self->GetAttribute(kAttributeCategory);
        if (category == kDrivewayCategory) label->mString = "cment";
        else if (category == kRugCategory) label->mString = "lino";
        else label->mString = "cpet";
        return true;
    }
    // The original asks GetObjectInfo afresh for every use.
    if (!(mData[kDataClaimLabelFlags] & 1) || !self->GetObjectInfo() || !self->GetObjectInfo()->GetStringOwner())
        return false;
    HeldTSString text(kClaimLabelTable, kClaimLabelEntry,
                      self->GetObjectInfo()->GetStringOwner()->GetPrivateGroup());
    if (text.Get()->mString.mString.empty()) return false;
    label->mString = text.Get()->mString.mString;
    return true;
}

void cTSObject::ApplyOwnerDataChange()
{
    if (mAppliedOwnerData == mOwnerData) return;
    const uint32_t oldValue = mAppliedOwnerData;
    mAppliedOwnerData = mOwnerData;
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZMessage2Standard *const message = new cRZMessage2Standard();
    message->AddRef();
    message->SetType(kOwnerDataChangedMessage);
    message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(mObjectId)));
    message->SetData2(oldValue);
    message->SetData3(mAppliedOwnerData);
    server->MessageSend(message);
    message->Release();
}

uint8_t cTSObject::CancelAction(uint32_t flag)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const HeldSelf held(self);
    bool debugging;
    uint8_t result;
    if (!mDebugService.Get() && !(mContext.Get() && mContext->TestingCheatsEnabled())) {
        debugging = false;
        result = 1;
        // No null check on the sim system (0x530f50 calls through it unchecked).
        const cRZString empty;
        static_cast<cITSSimSystem *>(GetCachedSingletonC())->SetStringD4(&empty);
    } else {
        debugging = true;
        result = self->ShowErrorReport(flag);
    }
    if (flag == 0) {
        As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->UnidentifiedSlot40();
        uint16_t errorCode = 0;
        if (mStateFlags & kStatePendingErrorCode) {
            errorCode = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->GetErrorCode();
            mStateFlags &= ~kStatePendingErrorCode;
        }
        if (errorCode != 0 && !debugging) {
            self->UnidentifiedSlot335();
            As<ifaces::GscObjectTable>(mObjectRegistry)->TryQueuedActionsWith(self);
            self->TryStartQueuedAction(nullptr, 0);
        }
    }
    return result;
}

uint8_t cTSObject::RunTreeByName(ifaces::TreeOwner *owner, uint32_t subjectId, const char *treeName, uint16_t *args,
                                 uint32_t result, uint32_t flag, uint8_t keepTemps)
{
    cRZString name(treeName);
    const uint32_t treeId = As<cITSBehavior>(owner)->FindTree(&name, false, false);
    if (static_cast<int16_t>(treeId) == 0) return 0;
    return As<ifaces::cTSObject>(this)->RunTree(owner, subjectId, treeId & 0xffff, args, result, flag, keepTemps);
}

bool cTSObject::QueueTreeCallWithOwner(cTSObject *stackObject, uint16_t *args, ifaces::TreeOwner *treeOwner,
                                       uint32_t treeId, uint32_t arg4, uint32_t flags)
{
    mContext->GetObjectTable()->ResetObjectAndNotify(static_cast<int16_t>(mObjectId));
    auto *const stack = As<ifaces::cTSObject>(stackObject);
    const uint16_t stackObjectId = stack->GetObjectId();
    if (!As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->PushTree(treeOwner, args, treeId, 0, mObjectId, stackObjectId, flags))
        return false;
    treesim::TopFrameChecked(static_cast<cEdithObject *>(this))->SetStackObjectId(stack->GetObjectId());
    As<ifaces::cTSObject>(this)->UnidentifiedSlot345(reinterpret_cast<ifaces::cTSObject *>(stackObject), arg4);
    return true;
}

bool cTSObject::QueueTreeCall(cTSObject *stackObject, uint16_t *args, uint32_t treeId, uint32_t arg4, uint32_t flags)
{
    mContext->GetObjectTable()->ResetObjectAndNotify(static_cast<int16_t>(mObjectId));
    auto *const stack = As<ifaces::cTSObject>(stackObject);
    const uint16_t stackObjectId = stack->GetObjectId();
    ifaces::TreeOwner *const owner = stack->GetTreeOwner();
    bool queued = false;
    if (As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->PushTree(owner, args, treeId, 0, mObjectId, stackObjectId, flags)) {
        treesim::TopFrameChecked(static_cast<cEdithObject *>(this))->SetStackObjectId(stack->GetObjectId());
        queued = true;
    }
    // For a person, slot 345 (0x51d8f0) records the reaction; its last argument (slot 247's fifth) also makes the
    // object the current interaction's group object. An object does nothing.
    As<ifaces::cTSObject>(this)->UnidentifiedSlot345(reinterpret_cast<ifaces::cTSObject *>(stackObject), arg4);
    return queued;
}

uint32_t cTSObject::GetInventoryGuid()
{
    return mInventoryGuid;
}

void cTSObject::SetInventoryGuid(uint32_t guid)
{
    mInventoryGuid = guid;
}

int32_t cTSObject::FindMaterialAnimIndex(cRZString *model, cRZString *subset, cRZString *material)
{
    cRZString suffix;
    for (const char *candidate : kMaterialSuffixes) {
        if (material->Find(candidate, 0, false) != -1) {
            suffix = candidate;
            break;
        }
    }
    int32_t found = -1;
    ifaces::cTSAnimTable *table = nullptr;
    ifaces::TokenObjectInfo *const info = As<ifaces::cTSObject>(this)->GetObjectInfo();
    // The object info is the object's selector (GetObjectInfo hands out its cITSObjectSelector face); unchecked
    // (0x52fe5e).
    As<cITSObjectSelector>(info)->LoadAnimTable(&table, kMaterialAnimTable);
    if (!table) return found;

    const int32_t count = static_cast<int16_t>(table->GetCount());
    const cRZString middle(std::string("_") + subset->mString + "_");
    cRZString base(*model);
    if (rzstring::EndsWith(base, kCresSuffix, kCresSuffixLength, true))
        base.mString.resize(model->Strlen() - kCresSuffixLength);
    base += "_";
    // An exact match ends the search; otherwise the last name holding the model, the subset and the suffix wins.
    for (int32_t i = 0; i < count; ++i) {
        auto *const entry = static_cast<cIGZString *>(table->GetString(i));
        const uint32_t length = entry->Strlen();
        const cRZString name(entry->Data(), length);
        if (material->mString == name.mString) {
            found = i;
            break;
        }
        if (name.Find(base, 0, false) != -1 && name.Find(middle, 0, false) != -1 &&
            (suffix.mString.empty() || name.Find(suffix, 0, false) != -1))
            found = i;
    }
    table->Release();
    return found;
}
